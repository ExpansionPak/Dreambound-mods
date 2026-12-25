// system tls: winhttp on windows, the distro's libcurl on linux

#include "https.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <dlfcn.h>
#endif

void MenuLog(const char* fmt, ...);

namespace {

constexpr size_t kMaxQueue = 4;
constexpr size_t kMaxReply = 2048;
constexpr int kTimeoutMs = 5000;

struct State {
    std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable idle;
    std::string url;
    std::deque<std::vector<uint8_t>> out;
    std::deque<std::vector<uint8_t>> in;
    bool busy = false;
    bool running = false;
};

// never freed, the thread outlives static destructors
State& S()
{
    static State* s = new State;
    return *s;
}

#ifdef _WIN32

struct Client {
    HINTERNET session = nullptr;
    HINTERNET host = nullptr;
    std::string url;
    std::wstring path;
    DWORD secure = 0;

    void Close()
    {
        if (host) {
            WinHttpCloseHandle(host);
        }
        host = nullptr;
    }

    bool Open(const std::string& to)
    {
        if (!session) {
            session = WinHttpOpen(L"Dreambound", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
            if (!session) {
                return false;
            }
            WinHttpSetTimeouts(session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
        }
        if (host && url == to) {
            return true;
        }
        Close();
        const std::wstring wide(to.begin(), to.end());
        URL_COMPONENTS parts{};
        parts.dwStructSize = sizeof(parts);
        parts.dwHostNameLength = parts.dwUrlPathLength = static_cast<DWORD>(-1);
        if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts)) {
            return false;
        }
        const std::wstring name(parts.lpszHostName, parts.dwHostNameLength);
        path.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
        secure = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
        host = WinHttpConnect(session, name.c_str(), parts.nPort, 0);
        url = to;
        return host != nullptr;
    }

    // http status, or minus the windows error
    long Post(const std::string& to, const std::vector<uint8_t>& body, std::vector<uint8_t>& reply)
    {
        if (!Open(to)) {
            return -static_cast<long>(GetLastError());
        }
        HINTERNET req = WinHttpOpenRequest(host, L"POST", path.c_str(), nullptr, nullptr, nullptr, secure);
        if (!req) {
            return -static_cast<long>(GetLastError());
        }
        long result = 0;
        DWORD status = 0;
        DWORD size = sizeof(status);
        const DWORD n = static_cast<DWORD>(body.size());
        if (WinHttpSendRequest(req, L"Content-Type: application/octet-stream", static_cast<DWORD>(-1),
                               const_cast<uint8_t*>(body.data()), n, n, 0)
            && WinHttpReceiveResponse(req, nullptr)
            && WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr)) {
            result = static_cast<long>(status);
            reply.resize(kMaxReply);
            size_t have = 0;
            DWORD got = 0;
            while (have < reply.size()
                   && WinHttpReadData(req, reply.data() + have, static_cast<DWORD>(reply.size() - have), &got) && got) {
                have += got;
            }
            reply.resize(have);
        } else {
            result = -static_cast<long>(GetLastError());
        }
        WinHttpCloseHandle(req);
        return result;
    }
};

#else

// libcurl's stable abi numbers
constexpr int kOptWriteData = 10001;
constexpr int kOptUrl = 10002;
constexpr int kOptPostFields = 10015;
constexpr int kOptHeaders = 10023;
constexpr int kOptPostSize = 60;
constexpr int kOptNoSignal = 99;
constexpr int kOptTimeoutMs = 155;
constexpr int kOptWriteFn = 20011;
constexpr int kInfoStatus = 0x200002;

size_t OnData(char* p, size_t size, size_t n, void* to)
{
    auto& reply = *static_cast<std::vector<uint8_t>*>(to);
    if (reply.size() + size * n > kMaxReply) {
        return 0;
    }
    reply.insert(reply.end(), p, p + size * n);
    return size * n;
}

struct Client {
    void* curl = nullptr;
    void* headers = nullptr;
    int (*setopt)(void*, int, ...) = nullptr;
    int (*perform)(void*) = nullptr;
    int (*getinfo)(void*, int, ...) = nullptr;
    bool tried = false;

    bool Open()
    {
        if (tried) {
            return curl != nullptr;
        }
        tried = true;
        void* lib = nullptr;
        for (const char* name : {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so"}) {
            if ((lib = dlopen(name, RTLD_NOW | RTLD_LOCAL))) {
                break;
            }
        }
        if (!lib) {
            MenuLog("no libcurl on this system, can't go online");
            return false;
        }
        const auto init = reinterpret_cast<void* (*)()>(dlsym(lib, "curl_easy_init"));
        const auto append = reinterpret_cast<void* (*)(void*, const char*)>(dlsym(lib, "curl_slist_append"));
        setopt = reinterpret_cast<int (*)(void*, int, ...)>(dlsym(lib, "curl_easy_setopt"));
        perform = reinterpret_cast<int (*)(void*)>(dlsym(lib, "curl_easy_perform"));
        getinfo = reinterpret_cast<int (*)(void*, int, ...)>(dlsym(lib, "curl_easy_getinfo"));
        if (!init || !append || !setopt || !perform || !getinfo) {
            return false;
        }
        curl = init();
        headers = append(append(nullptr, "Content-Type: application/octet-stream"), "Expect:");
        return curl != nullptr;
    }

    // http status, or minus the curl error
    long Post(const std::string& to, const std::vector<uint8_t>& body, std::vector<uint8_t>& reply)
    {
        if (!Open()) {
            return -1;
        }
        setopt(curl, kOptUrl, to.c_str());
        setopt(curl, kOptHeaders, headers);
        setopt(curl, kOptPostFields, body.data());
        setopt(curl, kOptPostSize, static_cast<long>(body.size()));
        setopt(curl, kOptNoSignal, 1L);
        setopt(curl, kOptTimeoutMs, static_cast<long>(kTimeoutMs));
        setopt(curl, kOptWriteFn, OnData);
        setopt(curl, kOptWriteData, &reply);
        if (const int error = perform(curl)) {
            return -error;
        }
        long status = 0;
        getinfo(curl, kInfoStatus, &status);
        return status;
    }
};

#endif

void Run()
{
    State& s = S();
    Client client;
    long last = 200;
    std::unique_lock<std::mutex> lock(s.mutex);
    for (;;) {
        s.wake.wait(lock, [&] { return !s.out.empty(); });
        const std::vector<uint8_t> body = std::move(s.out.front());
        s.out.pop_front();
        const std::string url = s.url;
        s.busy = true;
        lock.unlock();
        std::vector<uint8_t> reply;
        const long status = client.Post(url, body, reply);
        const bool ok = status == 200 || status == 204;
        if (!ok && status != last) {
            MenuLog("matchmaker request failed (%ld)", status);
        }
        last = ok ? 200 : status;
        lock.lock();
        s.busy = false;
        if (ok) {
            s.in.push_back(std::move(reply));
        }
        s.idle.notify_all();
    }
}

} // namespace

void HttpsStart(const std::string& url)
{
    State& s = S();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.url = url;
    if (!s.running) {
        s.running = true;
        std::thread(Run).detach();
    }
}

void HttpsPost(std::vector<uint8_t> body)
{
    State& s = S();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.out.size() >= kMaxQueue) {
        s.out.pop_front();
    }
    s.out.push_back(std::move(body));
    s.wake.notify_one();
}

bool HttpsTake(std::vector<uint8_t>& reply)
{
    State& s = S();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.in.empty()) {
        return false;
    }
    reply = std::move(s.in.front());
    s.in.pop_front();
    return true;
}

void HttpsFlush(int ms)
{
    State& s = S();
    std::unique_lock<std::mutex> lock(s.mutex);
    s.idle.wait_for(lock, std::chrono::milliseconds(ms), [&] { return s.out.empty() && !s.busy; });
}
