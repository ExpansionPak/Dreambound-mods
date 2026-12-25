// online lobby: matchmaker client, punching, host save to guests, restart into lockstep
// matchmaker: "DBMM" v1 over https, or udp when netplay.txt names a host:port

#include "https.h"
#include "lobby.h"
#include "turn.h"
#include "mods.h"
#include "seal.h"
#include "wc_mod_api.h"

std::string JoinNames();

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>
using SockLen = int;
#define CloseSock closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <unistd.h>
using SockLen = socklen_t;
#define CloseSock close

extern char** environ;
#endif

#ifdef _WIN32
static void SetEnv(const char* name, const char* value) { _putenv_s(name, value); }
static void UnsetEnv(const char* name) { _putenv_s(name, ""); }
#else
static void SetEnv(const char* name, const char* value) { setenv(name, value, 1); }
static void UnsetEnv(const char* name) { unsetenv(name); }
#endif

void MenuLog(const char* fmt, ...);
extern const WcModApi* g_api;

namespace fs = std::filesystem;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint8_t kMmVersion = 1;
constexpr uint8_t kHost = 1;
constexpr uint8_t kJoin = 2;
constexpr uint8_t kList = 3;
constexpr uint8_t kLeave = 4;
constexpr uint8_t kStart = 5;
constexpr uint8_t kRoom = 0x81;
constexpr uint8_t kRooms = 0x82;
constexpr uint8_t kError = 0x83;
constexpr uint8_t kRelay = 6;
constexpr uint8_t kRelayed = 0x84;
// cloudflare relay, https only: ask for a password, tell our relay address
constexpr uint8_t kTurn = 6;
constexpr uint8_t kTurnAt = 7;
constexpr uint8_t kTurnKey = 0x85;
constexpr auto kTurnAskEvery = std::chrono::seconds(2);
constexpr const char* kTurnServer = "turn.cloudflare.com:3478";
// no direct path by then: ask for a relay
constexpr auto kRelayAfter = std::chrono::seconds(3);
constexpr auto kRelayAskEvery = std::chrono::seconds(1);
constexpr uint8_t kErrNoRoom = 2;
constexpr uint8_t kErrMismatch = 4;

// p2p between lobby members
constexpr uint32_t kHello = 0x48504244; // DBPH
constexpr uint32_t kChunk = 0x56534244; // DBSV
constexpr uint32_t kChunkAck = 0x41534244; // DBSA
constexpr uint32_t kChunkSize = 1024;
constexpr uint32_t kWindow = 16;
// longest mod list in a hello
constexpr size_t kModsMax = 1000;
// mod download, guest asks for a window, host answers
constexpr uint32_t kModAsk = 0x514d4244;  // DBMQ
constexpr uint32_t kModData = 0x444d4244; // DBMD
constexpr uint32_t kModChunk = 1024;
constexpr uint32_t kModWindow = 48;
constexpr uint32_t kModMax = 80u << 20;
// host answers one guest at most this often, ~12 MB/s
constexpr auto kModPace = std::chrono::milliseconds(4);
// cloudflare drops more than ~50 Mbit
constexpr auto kModPaceTurn = std::chrono::milliseconds(16);
constexpr auto kModRetry = std::chrono::milliseconds(150);

// bump when lockstep, save sync or the menu archives change
constexpr uint32_t kBuild = 5;
constexpr uint8_t kRoomPrivate = 1;

constexpr auto kKeepalive = std::chrono::milliseconds(2000);
constexpr auto kPunchEvery = std::chrono::milliseconds(200);
// auto delay: frames covering worst one-way trip plus jitter
constexpr uint32_t kMinSamples = 5;
constexpr uint32_t kRttKeep = 16;
constexpr double kFrameMs = 1000.0 / 60.0;
constexpr double kJitterMs = 20.0;
constexpr uint32_t kMaxDelay = 8;
constexpr size_t kNameMax = 20;
// hello flags
constexpr uint8_t kHelloLocked = 1;
constexpr uint8_t kHelloBye = 2;
// guest turned the code mods down
constexpr uint8_t kHelloNoCode = 4;
// no hello this long: off the player list
constexpr auto kHelloStale = std::chrono::seconds(3);
constexpr auto kMmSilence = std::chrono::seconds(15);
// free request quota, ask less while nothing happens
constexpr auto kKeepaliveAlone = std::chrono::milliseconds(3000);
constexpr auto kKeepaliveReady = std::chrono::milliseconds(1000);
constexpr auto kListEvery = std::chrono::milliseconds(3000);
constexpr auto kHostRetry = std::chrono::milliseconds(3000);
constexpr auto kStunAsk = std::chrono::milliseconds(500);
constexpr auto kStunKeep = std::chrono::seconds(10);
constexpr uint32_t kStunTries = 4;
constexpr const char* kStunServers[] = {"stun.cloudflare.com:3478", "stun.l.google.com:19302"};
// never heard from someone in the room
constexpr auto kUnreachable = std::chrono::seconds(20);
constexpr auto kResendEvery = std::chrono::milliseconds(100);

// printable ascii, menu font safe
std::string CleanName(const std::string& in)
{
    std::string out;
    for (char c : in) {
        if (c >= 0x20 && c < 0x7F && out.size() < kNameMax) {
            out += c;
        }
    }
    return out.empty() ? "Dreambound Player" : out;
}

// room list carries 16 letters, the stock name has 17
std::string ListedName(const std::string& in)
{
    const std::string stock = CleanName("");
    return in == stock.substr(0, 16) ? stock : CleanName(in);
}

struct Member {
    bool present = false;
    sockaddr_in pub{};
    sockaddr_in local{};
    PairKey key{};
    // whatever answered a hello
    sockaddr_in heard{};
    bool reachable = false;
    // save upload to this guest
    uint32_t acked = 0;
    Clock::time_point lastSend{};
    // ping: their last stamp, when it came
    uint32_t theirStamp = 0;
    Clock::time_point stampAt{};
    bool haveStamp = false;
    std::array<uint32_t, kRttKeep> rtt{};
    uint32_t samples = 0;
    // their worst rtt to anyone, delay they confirmed
    uint32_t reportedRtt = 0;
    uint8_t ackedDelay = 0;
    // host's list they are ready for, 0 = not yet
    uint32_t modsReady = 0;
    bool saidNo = false;
    bool askedHost = false;
    Clock::time_point lastModAsk{};
    std::string name;
    // fallback through the matchmaker box
    Clock::time_point joinedAt{};
    Clock::time_point relayAsked{};
    sockaddr_in relay{};
    bool direct = false;
    Clock::time_point lastHello{};
};

struct Lobby {
    int sock = -1;
    // udp matchmaker, or the stun server with https
    sockaddr_in mm{};
    sockaddr_in local{};
    bool https = false;
    // what the internet sees, from stun
    sockaddr_in pub{};
    std::array<uint8_t, 12> stunId{};
    std::array<uint8_t, 8> token{};
    uint32_t stunAsked = 0;
    // relay: last ask, turned down for this room
    Clock::time_point turnAsked{};
    bool noTurn = false;
    Clock::time_point lastStun{};
    uint32_t fp = 0;
    LobbyPhase phase = LobbyPhase::Idle;
    uint32_t code = 0;
    uint32_t slot = 0;
    uint32_t cap = 4;
    bool started = false;
    // not in the room list, asked for / confirmed by the server
    bool wantPrivate = false;
    bool isPrivate = false;
    std::array<Member, 4> members{};
    Clock::time_point lastMm{};
    Clock::time_point lastKeep{};
    Clock::time_point lastPunch{};
    Clock::time_point lastList{};
    // host: file blob, guest: received
    std::vector<uint8_t> save;
    uint32_t saveTotal = 0;
    uint32_t saveHave = 0;
    bool saveDone = false;
    std::string mmText;
    std::string name = "Dreambound Player";
    // "auto" or a fixed frame count
    std::string delay = "auto";
    // host: locked pick, guest: host's locked pick
    uint32_t sessionDelay = 0;
    // the host's mods, everyone plays with exactly these
    std::string mods;
    bool haveMods = false;
    std::string warnedMods;
    // host: go without untested code mods
    bool dropCode = false;
    // guest: ModKeys said yes to, received, list turned down
    std::set<std::string> agreed;
    std::set<std::string> received;
    std::string turnedDown;
    // running download
    ModRef getting;
    std::vector<uint8_t> blob;
    std::vector<bool> got;
    uint32_t blobTotal = 0;
    uint32_t blobNext = 0;
    uint32_t windowEnd = 0;
    Clock::time_point lastAsk{};
    std::string failed;
    // host: packed mods, by hash
    std::map<std::string, std::vector<uint8_t>> packed;
    // question on screen
    LobbyAsk ask;
    bool asking = false;
    uint32_t askSlot = 0;
    // the question is who can join
    bool askRoom = false;
    // guest: exactly what the question names
    std::string askList;
    std::vector<std::string> askKeys;
    std::string root;
    LobbyNote note = LobbyNote::None;
    std::vector<LobbyRoom> rooms;
    bool listed = false;
};
Lobby L;

void Put32(std::vector<uint8_t>& b, uint32_t v)
{
    for (int i = 0; i < 4; ++i) {
        b.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
}

uint32_t Get32(const uint8_t* p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

void PutAddr(std::vector<uint8_t>& b, const sockaddr_in& a)
{
    const uint8_t* ip = reinterpret_cast<const uint8_t*>(&a.sin_addr.s_addr);
    b.insert(b.end(), ip, ip + 4);
    const uint16_t port = ntohs(a.sin_port);
    b.push_back(static_cast<uint8_t>(port));
    b.push_back(static_cast<uint8_t>(port >> 8));
}

sockaddr_in GetAddr(const uint8_t* p)
{
    sockaddr_in a{};
    a.sin_family = AF_INET;
    std::memcpy(&a.sin_addr.s_addr, p, 4);
    a.sin_port = htons(static_cast<uint16_t>(p[4] | (p[5] << 8)));
    return a;
}

bool Same(const sockaddr_in& a, const sockaddr_in& b)
{
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port && ViaTurn(a) == ViaTurn(b);
}

std::string AddrText(const sockaddr_in& a)
{
    char ip[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &a.sin_addr, ip, sizeof(ip));
    return (ViaTurn(a) ? "turn:" : "") + std::string(ip) + ":" + std::to_string(ntohs(a.sin_port));
}

std::string CodeText(uint32_t code)
{
    char c[5] = {};
    std::memcpy(c, &code, 4);
    return c;
}

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n\"");
    const size_t b = s.find_last_not_of(" \t\r\n\"");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// netplay.txt matchmaker overrides
constexpr const char* kDefaultMatchmaker = "https://rooms.jellyquest.dpdns.org/v1";

void ReadConfig()
{
    L.mmText = kDefaultMatchmaker;
    std::ifstream file(L.root + "/netplay.txt");
    for (std::string line; std::getline(file, line);) {
        line = Trim(line);
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) {
            continue;
        }
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key == "matchmaker") {
            L.mmText = value;
        } else if (key == "name") {
            L.name = CleanName(value);
        } else if (key == "online_delay") {
            L.delay = value;
        }
    }
    if (const char* e = std::getenv("DREAMBOUND_MM")) {
        L.mmText = e;
    }
}

bool Resolve(const std::string& text, sockaddr_in& out)
{
    const size_t colon = text.rfind(':');
    if (colon == std::string::npos) {
        return false;
    }
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(text.substr(0, colon).c_str(), text.substr(colon + 1).c_str(), &hints, &res) != 0 || !res) {
        return false;
    }
    std::memcpy(&out, res->ai_addr, sizeof(sockaddr_in));
    freeaddrinfo(res);
    return true;
}

// lan ip toward the matchmaker
sockaddr_in LocalIp()
{
    sockaddr_in a{};
    const int s = static_cast<int>(socket(AF_INET, SOCK_DGRAM, 0));
    if (s >= 0) {
        connect(s, reinterpret_cast<const sockaddr*>(&L.mm), sizeof(L.mm));
        SockLen len = sizeof(a);
        getsockname(s, reinterpret_cast<sockaddr*>(&a), &len);
        CloseSock(s);
    }
    return a;
}

std::string g_modVersion = "?";

// commit in bin/build.txt, next to the game
std::string GameBuild()
{
#ifdef _WIN32
    wchar_t exe[MAX_PATH * 4] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH * 4);
    const fs::path at = exe;
#else
    std::error_code ec;
    const fs::path at = fs::read_symlink("/proc/self/exe", ec);
#endif
    std::ifstream file(at.parent_path() / "build.txt");
    std::string id;
    file >> id;
    return id.empty() ? "dev" : id;
}

uint32_t Fingerprint()
{
    // fnv1a over game + build + versions
    uint32_t h = 2166136261u;
    for (const char* p = "SUKE01"; *p; ++p) {
        h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
    }
    for (int i = 0; i < 4; ++i) {
        h = (h ^ ((kBuild >> (i * 8)) & 0xFF)) * 16777619u;
    }
    // same mod version and same game build, or no match at all
    static const std::string versions = g_modVersion + "/" + GameBuild();
    for (const char c : versions) {
        h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    }
    return h;
}

bool OpenSocket()
{
    // every time, picks up a name changed in the launcher
    ReadConfig();
    // one relay per port
    if (L.sock >= 0 && TurnUsed()) {
        CloseSock(L.sock);
        L.sock = -1;
        TurnForget();
    }
    if (L.sock >= 0) {
        return true;
    }
    if (L.mmText.empty()) {
        MenuLog("no matchmaker set in netplay.txt");
        return false;
    }
    L.https = L.mmText.rfind("http", 0) == 0;
    const std::string server = L.https ? kStunServers[0] : L.mmText;
    if (!Resolve(server, L.mm)) {
        MenuLog("can't resolve %s", server.c_str());
        return false;
    }
    if (L.https) {
        std::random_device random;
        for (uint8_t& b : L.stunId) {
            b = static_cast<uint8_t>(random());
        }
        for (uint8_t& b : L.token) {
            b = static_cast<uint8_t>(random());
        }
        L.pub = {};
        L.stunAsked = 0;
        L.lastStun = {};
        HttpsStart(L.mmText);
    }
#ifdef _WIN32
    L.sock = static_cast<int>(socket(AF_INET, SOCK_DGRAM, 0));
    if (L.sock < 0) {
        return false;
    }
    u_long nb = 1;
    ioctlsocket(L.sock, FIONBIO, &nb);
#else
    L.sock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (L.sock < 0) {
        return false;
    }
    // kernel arrival time for pings
    const int on = 1;
    setsockopt(L.sock, SOL_SOCKET, SO_TIMESTAMPNS, &on, sizeof(on));
#endif
    sockaddr_in any{};
    any.sin_family = AF_INET;
    if (bind(L.sock, reinterpret_cast<sockaddr*>(&any), sizeof(any)) != 0) {
        CloseSock(L.sock);
        L.sock = -1;
        return false;
    }
    SockLen len = sizeof(any);
    getsockname(L.sock, reinterpret_cast<sockaddr*>(&any), &len);
    L.local = LocalIp();
    L.local.sin_port = any.sin_port;
    L.fp = Fingerprint();
    MenuLog("lobby socket %s, matchmaker %s", AddrText(L.local).c_str(), L.mmText.c_str());
    return true;
}

void Send(const sockaddr_in& to, const std::vector<uint8_t>& b)
{
    if (ViaTurn(to)) {
        TurnSend(L.sock, to, b.data(), b.size());
        return;
    }
    sendto(L.sock, reinterpret_cast<const char*>(b.data()), static_cast<int>(b.size()), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
}

// only goes out signed
void SendPeer(uint32_t i, const sockaddr_in& to, std::vector<uint8_t> b)
{
    if (!HasKey(L.members[i].key)) {
        return;
    }
    Seal(b, L.members[i].key, kSealLobby, L.slot);
    Send(to, b);
}

// slot of whoever signed it, 4 = nobody in this room
uint32_t SignedBy(const uint8_t* p, size_t& n)
{
    for (uint32_t i = 0; i < 4; ++i) {
        if (i != L.slot && L.members[i].present && Unseal(p, n, L.members[i].key, kSealLobby, i)) {
            return i;
        }
    }
    return 4;
}

void SendMm(const std::vector<uint8_t>& b)
{
    if (!L.https) {
        Send(L.mm, b);
        return;
    }
    // host and join need our public address, the poll retries
    if ((b[5] == kHost || b[5] == kJoin) && !L.pub.sin_port) {
        return;
    }
    std::vector<uint8_t> body;
    PutAddr(body, L.pub);
    body.insert(body.end(), L.token.begin(), L.token.end());
    body.insert(body.end(), b.begin(), b.end());
    HttpsPost(std::move(body));
}

void AskStun(Clock::time_point now)
{
    if (!L.https || now - L.lastStun < (L.pub.sin_port ? Clock::duration(kStunKeep) : Clock::duration(kStunAsk))) {
        return;
    }
    L.lastStun = now;
    if (!L.pub.sin_port && L.stunAsked && L.stunAsked % kStunTries == 0) {
        const char* next = kStunServers[L.stunAsked / kStunTries % std::size(kStunServers)];
        MenuLog("no stun answer, trying %s", next);
        Resolve(next, L.mm);
    }
    ++L.stunAsked;
    std::vector<uint8_t> b = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42};
    b.insert(b.end(), L.stunId.begin(), L.stunId.end());
    Send(L.mm, b);
}

void OnStun(const uint8_t* p, size_t n)
{
    if (n < 20 || p[0] != 1 || p[1] != 1 || std::memcmp(p + 8, L.stunId.data(), L.stunId.size()) != 0) {
        return;
    }
    for (size_t at = 20; at + 4 <= n;) {
        const uint32_t type = (p[at] << 8) | p[at + 1];
        const uint32_t size = (p[at + 2] << 8) | p[at + 3];
        const uint8_t* v = p + at + 4;
        if (at + 4 + size > n) {
            return;
        }
        // xor-mapped-address, ipv4
        if (type == 0x0020 && size >= 8 && v[1] == 1) {
            uint8_t ip[4];
            for (int i = 0; i < 4; ++i) {
                ip[i] = v[4 + i] ^ p[4 + i];
            }
            sockaddr_in a{};
            a.sin_family = AF_INET;
            std::memcpy(&a.sin_addr.s_addr, ip, 4);
            a.sin_port = htons(static_cast<uint16_t>(((v[2] << 8) | v[3]) ^ 0x2112));
            if (!Same(a, L.pub)) {
                MenuLog(L.pub.sin_port ? "public address changed" : "got our public address");
            }
            L.pub = a;
            return;
        }
        at += 4 + ((size + 3) & ~3u);
    }
}

std::vector<uint8_t> MmHeader(uint8_t kind)
{
    std::vector<uint8_t> b = {'D', 'B', 'M', 'M', kMmVersion, kind};
    Put32(b, L.fp);
    return b;
}

void SendHost()
{
    auto b = MmHeader(kHost);
    b.push_back(4);
    PutAddr(b, L.local);
    char name[16] = {};
    std::strncpy(name, L.name.c_str(), sizeof(name));
    b.insert(b.end(), name, name + 16);
    b.push_back(L.wantPrivate ? kRoomPrivate : 0);
    SendMm(b);
}

void SendJoin()
{
    auto b = MmHeader(kJoin);
    Put32(b, L.code);
    PutAddr(b, L.local);
    SendMm(b);
}

void SendCode(uint8_t kind)
{
    auto b = MmHeader(kind);
    Put32(b, L.code);
    SendMm(b);
}

void StopDownload()
{
    L.getting = {};
    L.blob.clear();
    L.got.clear();
    L.blobTotal = 0;
    L.blobNext = 0;
    L.windowEnd = 0;
    L.lastAsk = {};
}

void Reset()
{
    L.phase = LobbyPhase::Idle;
    L.code = 0;
    L.slot = 0;
    L.started = false;
    L.wantPrivate = false;
    L.isPrivate = false;
    L.members = {};
    if (L.sock >= 0) {
        TurnClose(L.sock);
    }
    L.turnAsked = {};
    L.noTurn = false;
    L.save.clear();
    L.saveTotal = 0;
    L.saveHave = 0;
    L.saveDone = false;
    L.sessionDelay = 0;
    L.mods.clear();
    L.haveMods = false;
    L.warnedMods.clear();
    L.dropCode = false;
    L.agreed.clear();
    L.received.clear();
    L.turnedDown.clear();
    L.failed.clear();
    StopDownload();
    L.packed.clear();
    L.asking = false;
    L.askRoom = false;
    ++L.ask.serial;
    L.rooms.clear();
    L.listed = false;
}

uint32_t NowMs(Clock::time_point at = Clock::now())
{
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count());
}

// lowest recent ping, rest is per-frame poll noise
uint32_t MemberRtt(const Member& m)
{
    const uint32_t n = std::min(m.samples, kRttKeep);
    if (!n) {
        return 0;
    }
    return *std::min_element(m.rtt.begin(), m.rtt.begin() + n);
}

uint32_t ModsHash()
{
    uint32_t h = 2166136261u;
    for (const char c : L.mods) {
        h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    }
    return h ? h : 1;
}

bool Untested(const ModRef& m)
{
    return m.code && !TrustedMod(m);
}

// once per list, on both sides
void WarnMods()
{
    const auto mods = ParseMods(L.mods);
    if (std::any_of(mods.begin(), mods.end(), Untested) && L.mods != L.warnedMods) {
        L.warnedMods = L.mods;
        L.note = LobbyNote::CodeMods;
    }
}

fs::path SessionRoot();

// what the match loads, gone after it
fs::path ModFolder()
{
    return SessionRoot() / ("p" + std::to_string(L.slot + 1)) / "mods";
}

// one folder per download, never shared
fs::path DownloadFolder(const ModRef& m)
{
    return SessionRoot() / ("p" + std::to_string(L.slot + 1)) / "downloads" / (m.hash + (m.code ? "c" : ""));
}

std::vector<ModRef> MissingMods()
{
    std::vector<ModRef> out;
    for (const ModRef& m : ParseMods(L.mods)) {
        if (!HaveMod(m) && !L.received.count(ModKey(m))) {
            out.push_back(m);
        }
    }
    return out;
}

// unknown mods the player has to say yes to first, own running ones don't count
std::vector<ModRef> Unanswered(bool code)
{
    std::vector<ModRef> out;
    for (const ModRef& m : ParseMods(L.mods)) {
        const bool have = code ? RunsMod(m) : HaveMod(m);
        if (m.code == code && !have && !TrustedMod(m) && !L.agreed.count(ModKey(m))) {
            out.push_back(m);
        }
    }
    return out;
}

bool ModsReady()
{
    return L.haveMods && MissingMods().empty() && Unanswered(true).empty() && Unanswered(false).empty();
}

std::string NameList(const std::vector<ModRef>& mods)
{
    std::string out;
    for (size_t i = 0; i < mods.size(); ++i) {
        const std::string name = mods[i].id.substr(0, 24);
        if (i && out.size() + name.size() > 40) {
            return out + " and " + std::to_string(mods.size() - i) + " more";
        }
        out += (i ? ", " : "") + name;
    }
    return out;
}

void Ask(LobbyAsk ask, uint32_t slot)
{
    ask.serial = L.ask.serial + 1;
    L.ask = std::move(ask);
    L.asking = true;
    L.askSlot = slot;
}

// be as blunt as possible to prevent people from fucking themselves over
void AskCodeMods(const std::vector<ModRef>& mods)
{
    LobbyAsk ask;
    ask.danger = true;
    ask.title = "THIS CAN GET YOU HACKED";
    ask.lines = {"The host wants you to run code mods:",
                 NameList(mods),
                 "A code mod is a program. It can steal your passwords,",
                 "delete your files or take over your PC.",
                 "We have NOT checked these. Say NO unless you know",
                 "and trust the host."};
    ask.no = "No, play without them";
    ask.yes = "Yes, I trust this person";
    Ask(ask, L.slot);
    MenuLog("asking about code mods: %s", NameList(mods).c_str());
}

void AskPlainMods(const std::vector<ModRef>& mods)
{
    LobbyAsk ask;
    ask.title = "Download these mods?";
    ask.lines = {"The host wants to send you mods:",
                 NameList(mods),
                 "They have no code in them, but we have NOT",
                 "checked them.",
                 "Say no if you don't trust the host.",
                 "They're deleted after the match."};
    ask.no = "No, play without them";
    ask.yes = "Yes, download them";
    Ask(ask, L.slot);
    MenuLog("asking about mods: %s", NameList(mods).c_str());
}

void FinishDownload()
{
    const ModRef mod = L.getting;
    const bool ok = UnpackMod(L.blob, mod, DownloadFolder(mod).u8string());
    StopDownload();
    if (ok) {
        L.received.insert(ModKey(mod));
        MenuLog("got %s from the host", mod.id.c_str());
    } else {
        L.failed = ModKey(mod);
    }
}

void AskChunks()
{
    std::vector<uint8_t> b;
    Put32(b, kModAsk);
    Put32(b, L.code);
    b.insert(b.end(), L.getting.hash.begin(), L.getting.hash.end()); // kHashLen
    Put32(b, L.blobNext);
    L.windowEnd = L.blobNext + kModWindow;
    L.lastAsk = Clock::now();
    SendPeer(0, L.members[0].heard, std::move(b));
}

// guest: get what is missing, ask first for untested code
void GuestMods()
{
    if (!L.haveMods || !L.members[0].reachable) {
        return;
    }
    // list changed under the question, its answer is worth nothing
    if (L.asking && L.askList != L.mods) {
        L.asking = false;
        ++L.ask.serial;
    }
    const auto missing = MissingMods();
    for (const bool code : {true, false}) {
        const auto open = Unanswered(code);
        if (open.empty()) {
            continue;
        }
        if (!L.asking && L.turnedDown != L.mods) {
            code ? AskCodeMods(open) : AskPlainMods(open);
            L.askList = L.mods;
            L.askKeys.clear();
            for (const ModRef& m : open) {
                L.askKeys.push_back(ModKey(m));
            }
        }
        return;
    }
    if (missing.empty()) {
        return;
    }
    const auto still = std::find_if(missing.begin(), missing.end(), [](const ModRef& m) { return ModKey(m) == ModKey(L.getting); });
    if (still == missing.end()) {
        StopDownload();
        const auto next = std::find_if(missing.begin(), missing.end(), [](const ModRef& m) { return ModKey(m) != L.failed; });
        if (next == missing.end()) {
            return;
        }
        L.getting = *next;
        MenuLog("getting %s from the host", next->id.c_str());
    }
    const uint32_t chunks = (L.blobTotal + kModChunk - 1) / kModChunk;
    const bool windowDone = L.blobTotal && L.blobNext >= std::min(L.windowEnd, chunks);
    if (windowDone || Clock::now() - L.lastAsk > kModRetry) {
        AskChunks();
    }
}

void OnModAsk(uint32_t by, const uint8_t* p, size_t n, const sockaddr_in& from)
{
    if (L.slot != 0 || n < 8 + kHashLen + 4 || Get32(p + 4) != L.code) {
        return;
    }
    Member* who = &L.members[by];
    const auto now = Clock::now();
    if (!who->reachable || !Same(who->heard, from) || now - who->lastModAsk < (ViaTurn(who->heard) ? kModPaceTurn : kModPace)) {
        return;
    }
    who->lastModAsk = now;
    const std::string hash(reinterpret_cast<const char*>(p + 8), kHashLen);
    if (!L.packed.count(hash)) {
        // only what is on our own list
        const auto list = ParseMods(L.mods);
        const auto m = std::find_if(list.begin(), list.end(), [&](const ModRef& r) { return r.hash == hash; });
        if (m == list.end()) {
            return;
        }
        L.packed[hash] = PackMod(*m);
        MenuLog("sending %s, %u KB", m->id.c_str(), static_cast<uint32_t>(L.packed[hash].size() / 1024));
    }
    const std::vector<uint8_t>& packed = L.packed[hash];
    const uint32_t total = static_cast<uint32_t>(packed.size());
    const uint32_t first = Get32(p + 8 + kHashLen);
    for (uint32_t i = 0; i < kModWindow; ++i) {
        const uint64_t off = (uint64_t(first) + i) * kModChunk;
        if (off >= total) {
            break;
        }
        std::vector<uint8_t> b;
        Put32(b, kModData);
        Put32(b, L.code);
        b.insert(b.end(), hash.begin(), hash.end());
        Put32(b, first + i);
        Put32(b, total);
        const size_t len = std::min<size_t>(kModChunk, total - off);
        b.insert(b.end(), packed.begin() + static_cast<std::ptrdiff_t>(off), packed.begin() + static_cast<std::ptrdiff_t>(off + len));
        SendPeer(by, from, std::move(b));
    }
}

void OnModData(uint32_t by, const uint8_t* p, size_t n)
{
    constexpr size_t kHead = 8 + kHashLen + 8;
    if (by != 0 || n <= kHead || Get32(p + 4) != L.code || L.getting.hash.empty()
        || L.getting.hash != std::string(reinterpret_cast<const char*>(p + 8), kHashLen)) {
        return;
    }
    const uint32_t at = Get32(p + 8 + kHashLen);
    const uint32_t total = Get32(p + 12 + kHashLen);
    if (!total || total > kModMax || (L.blobTotal && total != L.blobTotal)) {
        return;
    }
    const uint32_t chunks = (total + kModChunk - 1) / kModChunk;
    if (!L.blobTotal) {
        L.blobTotal = total;
        L.blob.assign(total, 0);
        L.got.assign(chunks, false);
    }
    const size_t len = n - kHead;
    if (at >= chunks || L.got[at] || len != std::min<size_t>(kModChunk, total - size_t(at) * kModChunk)) {
        return;
    }
    std::memcpy(L.blob.data() + size_t(at) * kModChunk, p + kHead, len);
    L.got[at] = true;
    while (L.blobNext < chunks && L.got[L.blobNext]) {
        ++L.blobNext;
    }
    if (L.blobNext == chunks) {
        FinishDownload();
    }
}

// a guest said no: the room is the host's, so the host picks
void HostMods()
{
    if (L.asking) {
        const Member& m = L.members[L.askSlot];
        if (!m.present || !m.saidNo) {
            L.asking = false;
            ++L.ask.serial;
        }
        return;
    }
    for (uint32_t i = 1; i < 4; ++i) {
        Member& m = L.members[i];
        if (!m.present || !m.saidNo || m.askedHost || L.dropCode) {
            continue;
        }
        m.askedHost = true;
        LobbyAsk ask;
        ask.title = "Play without your mods?";
        ask.lines = {(m.name.empty() ? "Player " + std::to_string(i + 1) : m.name) + " said no to your mods.",
                     "",
                     "Without them, mods we haven't checked are off for",
                     "everyone in this match.",
                     "If you keep them on, the game can't start until",
                     "that player says yes or leaves."};
        ask.no = "Keep them on";
        ask.yes = "Play without them";
        Ask(ask, i);
        return;
    }
}

bool EveryoneHasMods()
{
    for (uint32_t i = 1; i < 4; ++i) {
        if (L.members[i].present && L.members[i].modsReady != ModsHash()) {
            return false;
        }
    }
    return true;
}

uint32_t WorstRtt()
{
    uint32_t worst = 0;
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (m.present && i != L.slot) {
            worst = std::max({worst, MemberRtt(m), m.reportedRtt});
        }
    }
    return worst;
}

uint32_t DelayFor(uint32_t rttMs)
{
    const int fixed = std::atoi(L.delay.c_str());
    if (fixed > 0) {
        return static_cast<uint32_t>(std::min<int>(fixed, 30));
    }
    const uint32_t frames = static_cast<uint32_t>(std::ceil((rttMs / 2.0 + kJitterMs) / kFrameMs));
    return std::clamp<uint32_t>(frames, 1, kMaxDelay);
}

bool EnoughPings()
{
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (m.present && i != L.slot && m.samples < kMinSamples) {
            return false;
        }
    }
    return true;
}

fs::path NandRoot()
{
    if (const char* e = std::getenv("DREAMBOUND_NAND_ROOT"); e && *e) {
        return e;
    }
    // mods/netplay -> UserData/NAND
    return fs::path(L.root).parent_path().parent_path() / "NAND";
}

const char* kSaveDir = "title/00010004/53554b45/data";

// blob: u32 len + savedata.dat, u32 len + banner.bin
bool LoadSave()
{
    L.save.clear();
    for (const char* name : {"savedata.dat", "banner.bin"}) {
        std::ifstream f(NandRoot() / kSaveDir / name, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        Put32(L.save, static_cast<uint32_t>(data.size()));
        L.save.insert(L.save.end(), data.begin(), data.end());
    }
    L.saveTotal = static_cast<uint32_t>(L.save.size());
    MenuLog("host save %u bytes", L.saveTotal);
    return L.saveTotal > 8;
}

fs::path SessionRoot()
{
    return fs::absolute(fs::path(L.root)).parent_path().parent_path() / "NetplaySession";
}

// per slot, two local copies never share one
fs::path SessionNand()
{
    return SessionRoot() / ("p" + std::to_string(L.slot + 1)) / "NAND";
}

bool WriteSessionNand()
{
    std::error_code ec;
    const fs::path nand = SessionNand();
    fs::remove_all(nand, ec);
    fs::create_directories(nand / kSaveDir, ec);
    size_t at = 0;
    for (const char* name : {"savedata.dat", "banner.bin"}) {
        if (at + 4 > L.save.size()) {
            return false;
        }
        const uint32_t n = Get32(&L.save[at]);
        at += 4;
        if (at + n > L.save.size()) {
            return false;
        }
        std::ofstream f(nand / kSaveDir / name, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(&L.save[at]), n);
        at += n;
        if (!f) {
            return false;
        }
    }
    return true;
}

// host only, real NAND to copy the session save back into
constexpr const char* kSaveBackEnv = "DREAMBOUND_NET_SAVE_BACK";

void SaveBack()
{
    const char* real = std::getenv(kSaveBackEnv);
    const char* session = std::getenv("DREAMBOUND_NAND_ROOT");
    if (!real || !*real || !session || !*session) {
        return;
    }
    std::error_code ec;
    const fs::path to = fs::path(real) / kSaveDir;
    fs::create_directories(to, ec);
    for (const char* name : {"savedata.dat", "banner.bin"}) {
        const fs::path from = fs::path(session) / kSaveDir / name;
        if (!fs::is_regular_file(from, ec) || fs::file_size(from, ec) == 0) {
            continue;
        }
        const fs::path tmp = to / (std::string(name) + ".new");
        fs::copy_file(from, tmp, fs::copy_options::overwrite_existing, ec);
        if (!ec) {
            fs::rename(tmp, to / name, ec);
        }
        if (ec) {
            MenuLog("session save copy failed at %s", name);
            return;
        }
    }
    MenuLog("session save copied to the host save");
}

} // namespace

// checked again right before the match, only what passes gets loaded
static bool StageMods(const std::vector<ModRef>& list, std::set<std::string>& staged)
{
    std::error_code ec;
    const fs::path to = ModFolder();
    fs::remove_all(to, ec);
    for (const ModRef& m : list) {
        if (!L.received.count(ModKey(m))) {
            continue;
        }
        const fs::path from = DownloadFolder(m) / m.id;
        fs::create_directories(to, ec);
        fs::copy(from, to / m.id, fs::copy_options::recursive, ec);
        if (ec || !CheckMod(m, to.u8string())) {
            MenuLog("%s changed since the download, not starting", m.id.c_str());
            fs::remove_all(to, ec);
            return false;
        }
        staged.insert(ModKey(m));
    }
    return true;
}

// lockstep slots are the present members, packed
void LobbyRestart()
{
    const auto list = ParseMods(L.mods);
    std::set<std::string> staged;
    if (!StageMods(list, staged)) {
        LobbyLeave();
        L.note = LobbyNote::Lost;
        return;
    }
    std::string peers;
    std::string keys;
    uint32_t mySlot = 0;
    uint32_t n = 0;
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (!m.present) {
            continue;
        }
        if (i == L.slot) {
            mySlot = n;
            peers += "0.0.0.0:" + std::to_string(ntohs(L.local.sin_port));
        } else {
            peers += AddrText(m.reachable ? m.heard : m.pub);
        }
        peers += ",";
        keys += KeyText(m.key) + ",";
        ++n;
    }
    peers.pop_back();
    // everyone on a copy of the host save, host gets it back at the end
    if (!WriteSessionNand()) {
        MenuLog("session save write failed");
        return;
    }
    if (L.slot == 0) {
        SetEnv(kSaveBackEnv, fs::absolute(NandRoot()).string().c_str());
    } else {
        UnsetEnv(kSaveBackEnv);
    }
    const std::string nand = SessionNand().string();
    SetEnv("DREAMBOUND_NAND_ROOT", nand.c_str());
    SetEnv("DREAMBOUND_NET_SLOT", std::to_string(mySlot).c_str());
    SetEnv("DREAMBOUND_NET_PEERS", peers.c_str());
    SetEnv("DREAMBOUND_NET_KEYS", keys.c_str());
    SetEnv("DREAMBOUND_NET_DELAY", std::to_string(L.sessionDelay).c_str());
    const std::string turn = TurnSave();
    if (turn.empty()) {
        UnsetEnv("DREAMBOUND_NET_TURN");
    } else {
        SetEnv("DREAMBOUND_NET_TURN", turn.c_str());
    }
    // carried into the session for netplay.info
    SetEnv("DREAMBOUND_NET_ROOM", L.isPrivate ? "private" : LobbyCodeText(L.code).c_str());
    SetEnv("DREAMBOUND_NET_NAMES", JoinNames().c_str());
    std::string mods = "netplay";
    std::string codeOk;
    for (const std::string& id : HelperMods()) {
        if (std::none_of(list.begin(), list.end(), [&](const ModRef& m) { return m.id == id; })) {
            mods += "," + id;
        }
    }
    for (const ModRef& m : list) {
        mods += "," + m.id;
        if (staged.count(ModKey(m)) && m.code && (TrustedMod(m) || L.agreed.count(ModKey(m)))) {
            codeOk += (codeOk.empty() ? "" : ",") + m.id;
        }
    }
    SetEnv("DREAMBOUND_SESSION_MODS", mods.c_str());
    UnsetEnv("DREAMBOUND_MODS_EXTRA");
    UnsetEnv("DREAMBOUND_MODS_CODE_OK");
    if (!staged.empty()) {
        SetEnv("DREAMBOUND_MODS_EXTRA", fs::absolute(ModFolder()).u8string().c_str());
        SetEnv("DREAMBOUND_MODS_CODE_OK", codeOk.c_str());
    }
    MenuLog("restarting into session: slot %u peers %s", mySlot, peers.c_str());
    if (L.sock >= 0) {
        CloseSock(L.sock);
        L.sock = -1;
    }
    SpawnSelf();
}

#ifdef _WIN32
void SpawnSelf()
{
    wchar_t exe[MAX_PATH * 4] = {};
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH * 4) == 0) {
        MenuLog("restart failed, no exe path");
        return;
    }
    std::wstring line = GetCommandLineW();
    std::fflush(nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        MenuLog("restart failed (%lu)", GetLastError());
        return;
    }
    MenuLog("session started as pid %lu", pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    std::fflush(nullptr);
    _exit(0);
}
#else
void SpawnSelf()
{
    std::ifstream cmd("/proc/self/cmdline", std::ios::binary);
    std::string all((std::istreambuf_iterator<char>(cmd)), std::istreambuf_iterator<char>());
    std::vector<std::string> args;
    for (size_t at = 0; at < all.size();) {
        const size_t end = all.find('\0', at);
        args.push_back(all.substr(at, end - at));
        at = end == std::string::npos ? all.size() : end + 1;
    }
    std::vector<char*> argv;
    for (auto& a : args) {
        argv.push_back(a.data());
    }
    argv.push_back(nullptr);
    std::fflush(nullptr);
    // fresh process, clean signals, only stdio
    char exe[4096] = {};
    const ssize_t exeLen = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (exeLen <= 0) {
        MenuLog("restart failed, no exe path");
        return;
    }
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    sigset_t noSignals;
    sigset_t allSignals;
    sigemptyset(&noSignals);
    sigfillset(&allSignals);
    posix_spawnattr_setsigmask(&attr, &noSignals);
    posix_spawnattr_setsigdefault(&attr, &allSignals);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSID);
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    // our stdio is the runtime's log pipe, gone once we exit
    const char* outFd = std::getenv("DREAMBOUND_STDOUT_FD");
    const char* errFd = std::getenv("DREAMBOUND_STDERR_FD");
    if (outFd && errFd) {
        posix_spawn_file_actions_adddup2(&files, std::atoi(outFd), 1);
        posix_spawn_file_actions_adddup2(&files, std::atoi(errFd), 2);
    } else {
        posix_spawn_file_actions_addopen(&files, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
    }
    posix_spawn_file_actions_addclosefrom_np(&files, 3);
    pid_t pid = 0;
    const int err = posix_spawn(&pid, exe, &files, &attr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&attr);
    if (err != 0) {
        MenuLog("restart failed (%d)", err);
        return;
    }
    MenuLog("session started as pid %d", static_cast<int>(pid));
    std::fflush(nullptr);
    _exit(0);
}
#endif

namespace {

void SendTurnAt(const sockaddr_in& at)
{
    auto b = MmHeader(kTurnAt);
    Put32(b, L.code);
    PutAddr(b, at);
    SendMm(b);
}

void OnRoom(const uint8_t* p, size_t n)
{
    constexpr size_t kKeys = 13 + 4 * 19;
    if (n < kKeys || p[10] >= 4) {
        return;
    }
    const bool keys = n >= kKeys + 4 * sizeof(PairKey);
    if (!keys && L.phase != LobbyPhase::InRoom) {
        MenuLog("room server sent no keys, too old for this version");
    }
    const size_t flagsAt = kKeys + 4 * sizeof(PairKey);
    const bool hidden = n > flagsAt && (p[flagsAt] & kRoomPrivate);
    if (L.phase == LobbyPhase::Hosting && L.wantPrivate && !hidden) {
        MenuLog("room server can't do private rooms, closing it");
        L.code = Get32(p + 6);
        SendCode(kLeave);
        Reset();
        L.note = LobbyNote::Lost;
        return;
    }
    if (L.phase == LobbyPhase::Searching || L.phase == LobbyPhase::Hosting) {
        L.phase = LobbyPhase::InRoom;
        MenuLog(hidden ? "private room" : "public room");
    }
    L.isPrivate = hidden;
    L.code = Get32(p + 6);
    L.slot = p[10];
    L.started = p[11] != 0;
    L.cap = p[12];
    for (uint32_t i = 0; i < 4; ++i) {
        const uint8_t* e = p + 13 + i * 13;
        Member& m = L.members[i];
        const bool present = e[0] != 0;
        const sockaddr_in pub = GetAddr(e + 1);
        PairKey key{};
        if (keys) {
            std::memcpy(key.data(), p + kKeys + i * key.size(), key.size());
        }
        if (!present || !m.present || !Same(m.pub, pub) || m.key != key) {
            m = Member{};
            m.joinedAt = Clock::now();
        }
        m.key = key;
        m.present = present;
        m.pub = pub;
        m.local = GetAddr(e + 7);
        const uint8_t* at = p + 13 + 4 * 13 + i * 6;
        const sockaddr_in relay = GetAddr(at);
        if (i == L.slot) {
            // room doesn't know our relay yet
            sockaddr_in ours{};
            if (TurnAddress(ours) && !Same(ours, relay)) {
                SendTurnAt(ours);
            }
        } else if (i < L.slot && relay.sin_port && !Same(relay, m.relay)) {
            m.relay = relay;
            MenuLog("player %u has a relay", i + 1);
        }
    }
}

// the earlier slot brings the relay
void AskTurn(Clock::time_point now)
{
    bool need = false;
    for (uint32_t i = L.slot + 1; i < 4; ++i) {
        const Member& m = L.members[i];
        if (m.present && !m.direct && now - m.joinedAt > kRelayAfter) {
            need = true;
            TurnPermit(m.pub);
        }
    }
    if (need && !TurnUsed() && !L.noTurn && now - L.turnAsked > kTurnAskEvery) {
        L.turnAsked = now;
        SendCode(kTurn);
    }
    const bool had = TurnActive();
    TurnTick(L.sock);
    if (had && !TurnActive()) {
        L.noTurn = true;
    }
}

void OnTurnKey(const uint8_t* p, size_t n)
{
    if (n < 8 || n < 8u + p[6] || n < 8u + p[6] + p[7 + p[6]] || TurnUsed() || L.phase != LobbyPhase::InRoom) {
        return;
    }
    const std::string user(reinterpret_cast<const char*>(p + 7), p[6]);
    const std::string pass(reinterpret_cast<const char*>(p + 8 + p[6]), p[7 + p[6]]);
    sockaddr_in server{};
    if (user.empty() || !Resolve(kTurnServer, server)) {
        MenuLog("no relay right now");
        L.noTurn = true;
        return;
    }
    MenuLog("no direct way to everyone, asking for a relay");
    TurnStart(server, user, pass);
}

bool ForceRelay()
{
    static const bool force = std::getenv("DREAMBOUND_FORCE_RELAY") != nullptr;
    return force;
}

void OnRelayed(const uint8_t* p, size_t n)
{
    if (n < 13 || Get32(p + 6) != L.code || p[10] >= 4) {
        return;
    }
    Member& m = L.members[p[10]];
    const uint16_t port = static_cast<uint16_t>(p[11] | (p[12] << 8));
    if (!m.present || !port || m.relay.sin_port == htons(port)) {
        return;
    }
    m.relay = L.mm;
    m.relay.sin_port = htons(port);
    MenuLog("relay to player %u on port %u", p[10] + 1, port);
}

void OnHello(uint32_t by, const uint8_t* p, size_t n, const sockaddr_in& from, Clock::time_point arrived)
{
    if (n < 9 || Get32(p + 4) != L.code || p[8] != by) {
        return;
    }
    Member& m = L.members[p[8]];
    if (!m.present) {
        return;
    }
    m.lastHello = arrived;
    if (n >= 24) {
        const uint8_t flags = p[9];
        if (flags & kHelloBye) {
            MenuLog("player %u closed the game", p[8] + 1);
            if (p[8] == 0 && L.slot != 0) {
                Reset();
                L.note = LobbyNote::HostLeft;
            } else {
                m = Member{};
            }
            return;
        }
        m.theirStamp = Get32(p + 10);
        m.stampAt = arrived;
        m.haveStamp = true;
        const uint32_t echo = Get32(p + 14);
        if (echo) {
            const uint32_t rtt = NowMs(arrived) - echo;
            if (rtt < 5000) {
                m.rtt[m.samples % kRttKeep] = rtt;
                ++m.samples;
            }
        }
        m.reportedRtt = Get32(p + 18) & 0xFFFF;
        const uint8_t delay = p[22];
        if (p[8] == 0 && L.slot != 0 && (flags & kHelloLocked) && delay && L.sessionDelay != delay) {
            L.sessionDelay = delay;
            MenuLog("host picked delay %u", delay);
        }
        if (L.slot == 0) {
            m.ackedDelay = (flags & kHelloLocked) ? delay : 0;
        }
        if (n >= 25 && p[24] <= kNameMax && n >= 25u + p[24]) {
            const std::string name = CleanName(std::string(reinterpret_cast<const char*>(p + 25), p[24]));
            if (name != m.name) {
                m.name = name;
                MenuLog("player %u is %s", p[8] + 1, name.c_str());
            }
            // mods: ready for this list, the host's list
            const size_t at = 25u + p[24];
            const size_t len = at + 6 <= n ? p[at + 4] | (p[at + 5] << 8) : SIZE_MAX;
            if (len <= kModsMax && at + 6 + len <= n) {
                m.modsReady = Get32(p + at);
                const bool saidNo = (flags & kHelloNoCode) != 0;
                if (saidNo != m.saidNo) {
                    m.saidNo = saidNo;
                    m.askedHost = false;
                }
                if (p[8] == 0 && L.slot != 0) {
                    const std::string list(reinterpret_cast<const char*>(p + at + 6), len);
                    if (!L.haveMods || list != L.mods) {
                        MenuLog("host's mods: %s", list.empty() ? "none" : ModText(ParseMods(list)).c_str());
                        L.mods = list;
                        L.haveMods = true;
                        L.failed.clear();
                    }
                    if ((flags & kHelloLocked) && ModsReady()) {
                        WarnMods();
                    }
                }
            }
        }
    }
    const bool viaRelay = ViaTurn(from) || (m.relay.sin_port && Same(from, m.relay));
    if (!viaRelay && ForceRelay()) {
        return;
    }
    // direct beats relay once seen
    if (viaRelay && m.direct) {
        return;
    }
    if (!m.reachable || (!viaRelay && !m.direct)) {
        MenuLog("player %u reachable at %s%s", p[8] + 1, AddrText(from).c_str(), viaRelay ? " (relay)" : "");
    }
    m.reachable = true;
    m.direct = !viaRelay;
    m.heard = from;
}

// guest side
void OnChunk(uint32_t by, const uint8_t* p, size_t n, const sockaddr_in& from)
{
    if (by != 0 || n < 16 || Get32(p + 4) != L.code) {
        return;
    }
    const uint32_t off = Get32(p + 8);
    const uint32_t total = Get32(p + 12);
    const uint32_t len = static_cast<uint32_t>(n - 16);
    if (total > (1u << 24)) {
        return;
    }
    if (L.saveTotal != total) {
        L.save.assign(total, 0);
        L.saveTotal = total;
        L.saveHave = 0;
    }
    if (off == L.saveHave && off + len <= total) {
        std::memcpy(&L.save[off], p + 16, len);
        L.saveHave += len;
    }
    if (L.saveHave == total && !L.saveDone) {
        L.saveDone = true;
        MenuLog("got host save, %u bytes", total);
    }
    std::vector<uint8_t> b;
    Put32(b, kChunkAck);
    Put32(b, L.code);
    Put32(b, L.saveHave);
    SendPeer(by, from, std::move(b));
}

// host side
void OnChunkAck(uint32_t by, const uint8_t* p, size_t n)
{
    if (L.slot != 0 || n < 12 || Get32(p + 4) != L.code) {
        return;
    }
    Member& m = L.members[by];
    m.acked = std::max(m.acked, Get32(p + 8));
}

void OnMm(const uint8_t* buf, size_t n)
{
    if (n < 6 || std::memcmp(buf, "DBMM", 4) != 0) {
        return;
    }
    L.lastMm = Clock::now();
    if (buf[5] == kRelayed && !L.https) {
        OnRelayed(buf, n);
    } else if (buf[5] == kTurnKey && L.https) {
        OnTurnKey(buf, n);
    } else if (buf[5] == kRoom && L.phase != LobbyPhase::Browsing) {
        OnRoom(buf, n);
    } else if (buf[5] == kRooms && L.phase == LobbyPhase::Browsing && n >= 7) {
        L.rooms.clear();
        L.listed = true;
        const uint32_t count = buf[6];
        for (uint32_t i = 0; i < count && 7 + (i + 1) * 22 <= n; ++i) {
            const uint8_t* e = buf + 7 + i * 22;
            const char* name = reinterpret_cast<const char*>(e + 6);
            L.rooms.push_back({Get32(e), e[4], e[5], ListedName(std::string(name, strnlen(name, 16)))});
        }
    } else if (buf[5] == kError && n >= 7) {
        MenuLog("matchmaker error %u", buf[6]);
        const bool gone = buf[6] == kErrNoRoom && L.phase == LobbyPhase::InRoom;
        if (gone || L.phase == LobbyPhase::Hosting) {
            const bool guest = gone && L.slot != 0;
            Reset();
            L.note = guest ? LobbyNote::HostLeft : LobbyNote::Lost;
        } else if (L.phase == LobbyPhase::Searching) {
            // full, gone or another version, back to the list
            L.code = 0;
            L.phase = LobbyPhase::Browsing;
            L.lastList = {};
            L.note = buf[6] == kErrMismatch ? LobbyNote::OtherVersion : LobbyNote::JoinFailed;
        }
    }
}

void Receive()
{
    uint8_t buf[2048];
    for (;;) {
        sockaddr_in from{};
#ifdef _WIN32
        SockLen len = sizeof(from);
        int n = recvfrom(L.sock, reinterpret_cast<char*>(buf), sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from), &len);
        const auto arrived = Clock::now();
#else
        socklen_t len = sizeof(from);
        iovec iov{buf, sizeof(buf)};
        alignas(cmsghdr) char ctrl[64];
        msghdr msg{};
        msg.msg_name = &from;
        msg.msg_namelen = len;
        msg.msg_iov = &iov;
        msg.msg_iovlen = 1;
        msg.msg_control = ctrl;
        msg.msg_controllen = sizeof(ctrl);
        ssize_t n = recvmsg(L.sock, &msg, 0);
        auto arrived = Clock::now();
        // nothing read, ctrl is junk
        if (n <= 0) {
            return;
        }
        for (cmsghdr* c = CMSG_FIRSTHDR(&msg); c; c = CMSG_NXTHDR(&msg, c)) {
            if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_TIMESTAMPNS) {
                timespec ts{};
                std::memcpy(&ts, CMSG_DATA(c), sizeof(ts));
                timespec real{};
                clock_gettime(CLOCK_REALTIME, &real);
                const int64_t ageNs = (int64_t(real.tv_sec) - ts.tv_sec) * 1000000000 + (real.tv_nsec - ts.tv_nsec);
                if (ageNs > 0 && ageNs < 1000000000) {
                    arrived -= std::chrono::nanoseconds(ageNs);
                }
            }
        }
#endif
        if (n <= 0) {
            return;
        }
        std::memset(from.sin_zero, 0, sizeof(from.sin_zero));
        size_t inner = static_cast<size_t>(n);
        if (TurnTake(buf, inner, from)) {
            n = static_cast<int>(inner);
        }
        if (Same(from, L.mm)) {
            if (L.https) {
                OnStun(buf, static_cast<size_t>(n));
            } else {
                OnMm(buf, static_cast<size_t>(n));
            }
            continue;
        }
        if (n < 4 || L.phase != LobbyPhase::InRoom) {
            continue;
        }
        size_t size = static_cast<size_t>(n);
        const uint32_t by = SignedBy(buf, size);
        if (by >= 4 || size < 4) {
            continue;
        }
        switch (Get32(buf)) {
        case kHello:
            OnHello(by, buf, size, from, arrived);
            break;
        case kChunk:
            OnChunk(by, buf, size, from);
            break;
        case kModAsk:
            OnModAsk(by, buf, size, from);
            break;
        case kModData:
            OnModData(by, buf, size);
            break;
        case kChunkAck:
            OnChunkAck(by, buf, size);
            break;
        default:
            break;
        }
    }
}

void Punch(uint8_t extra = 0)
{
    const uint32_t worst = WorstRtt();
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (!m.present || i == L.slot) {
            continue;
        }
        std::vector<uint8_t> b;
        Put32(b, kHello);
        Put32(b, L.code);
        b.push_back(static_cast<uint8_t>(L.slot));
        // guests echo the host's lock back
        b.push_back(static_cast<uint8_t>((L.sessionDelay ? kHelloLocked : 0) | (L.turnedDown == L.mods && !L.mods.empty() ? kHelloNoCode : 0) | extra));
        Put32(b, NowMs() | 1);
        const uint32_t held = static_cast<uint32_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - m.stampAt).count());
        Put32(b, m.haveStamp ? m.theirStamp + held : 0);
        Put32(b, std::min<uint32_t>(worst, 0xFFFF));
        b.push_back(static_cast<uint8_t>(L.sessionDelay));
        b.push_back(0);
        b.push_back(static_cast<uint8_t>(L.name.size()));
        b.insert(b.end(), L.name.begin(), L.name.end());
        Put32(b, L.slot != 0 && ModsReady() ? ModsHash() : 0);
        const std::string list = L.slot == 0 ? L.mods : "";
        b.push_back(static_cast<uint8_t>(list.size()));
        b.push_back(static_cast<uint8_t>(list.size() >> 8));
        b.insert(b.end(), list.begin(), list.end());
        if (m.relay.sin_port) {
            SendPeer(i, m.relay, b);
        }
        if (m.direct) {
            SendPeer(i, m.heard, b);
            continue;
        }
        if (ViaTurn(m.heard)) {
            SendPeer(i, m.heard, b);
        }
        SendPeer(i, m.pub, b);
        if (m.local.sin_addr.s_addr && !Same(m.local, m.pub)) {
            SendPeer(i, m.local, b);
        }
    }
}

void UploadSave()
{
    const auto now = Clock::now();
    for (uint32_t i = 1; i < 4; ++i) {
        Member& m = L.members[i];
        if (!m.present || !m.reachable || m.acked >= L.saveTotal || now - m.lastSend < kResendEvery) {
            continue;
        }
        m.lastSend = now;
        for (uint32_t k = 0; k < kWindow; ++k) {
            const uint32_t off = m.acked + k * kChunkSize;
            if (off >= L.saveTotal) {
                break;
            }
            std::vector<uint8_t> b;
            Put32(b, kChunk);
            Put32(b, L.code);
            Put32(b, off);
            Put32(b, L.saveTotal);
            const uint32_t len = std::min(kChunkSize, L.saveTotal - off);
            b.insert(b.end(), L.save.begin() + off, L.save.begin() + off + len);
            SendPeer(i, m.heard, std::move(b));
        }
    }
}

bool EveryoneHasSave()
{
    for (uint32_t i = 1; i < 4; ++i) {
        const Member& m = L.members[i];
        if (m.present && (!m.reachable || m.acked < L.saveTotal)) {
            return false;
        }
    }
    return true;
}

} // namespace

void LobbyInit(const char* root, const char* version)
{
    g_modVersion = version ? version : "?";
    L.root = root;
    ModsInit(root);
    // left from the last match
    if (!std::getenv("DREAMBOUND_NET_SLOT")) {
        std::error_code ec;
        for (int i = 1; i <= 4; ++i) {
            for (const char* name : {"mods", "downloads"}) {
                fs::remove_all(SessionRoot() / ("p" + std::to_string(i)) / name, ec);
            }
        }
    }
}

void LobbyErrorRelaunch(bool showLater)
{
    SaveBack();
    UnsetEnv(kSaveBackEnv);
    for (const char* name : {"DREAMBOUND_NET_SLOT", "DREAMBOUND_NET_PEERS", "DREAMBOUND_NET_KEYS", "DREAMBOUND_NET_DELAY", "DREAMBOUND_NET_TURN", "DREAMBOUND_NAND_ROOT"}) {
        UnsetEnv(name);
    }
    for (const char* name : {"DREAMBOUND_SESSION_MODS", "DREAMBOUND_MODS_EXTRA", "DREAMBOUND_MODS_CODE_OK"}) {
        UnsetEnv(name);
    }
    UnsetEnv("DREAMBOUND_NET_ROOM");
    UnsetEnv("DREAMBOUND_NET_NAMES");
    if (showLater) {
        SetEnv("DREAMBOUND_NET_ERROR", "1");
    }
    MenuLog("session lost, back to the title screen");
    SpawnSelf();
}

bool LobbyTakeBootError()
{
    const char* e = std::getenv("DREAMBOUND_NET_ERROR");
    if (!e || !*e) {
        return false;
    }
    UnsetEnv("DREAMBOUND_NET_ERROR");
    return true;
}

bool LobbyHost(bool hidden)
{
    if (!OpenSocket()) {
        return false;
    }
    Reset();
    if (!LoadSave()) {
        MenuLog("no save to host with");
        return false;
    }
    L.mods = ModText(RunningMods(true));
    L.haveMods = true;
    MenuLog("our mods for the room: %s", L.mods.empty() ? "none" : L.mods.c_str());
    L.wantPrivate = hidden;
    L.phase = LobbyPhase::Hosting;
    L.lastMm = Clock::now();
    L.lastList = {};
    return true;
}

void LobbyAskHost()
{
    LobbyAsk ask;
    ask.title = "Who can join?";
    ask.lines = {"Anyone:",
                 "Your room shows up in the room list.",
                 "",
                 "Friends only:",
                 "Your room is hidden. People need your room code",
                 "to get in."};
    ask.no = "Anyone";
    ask.yes = "Friends only";
    Ask(ask, 0);
    L.askRoom = true;
}

bool LobbyAsksHost()
{
    return L.asking && L.askRoom;
}

void LobbyDropAsk()
{
    L.asking = false;
    L.askRoom = false;
    ++L.ask.serial;
}

bool LobbyPrivate()
{
    return L.phase == LobbyPhase::InRoom && L.isPrivate;
}

bool LobbyBrowse()
{
    if (!OpenSocket()) {
        return false;
    }
    Reset();
    L.phase = LobbyPhase::Browsing;
    L.lastMm = Clock::now();
    L.lastList = {};
    return true;
}

const std::vector<LobbyRoom>& LobbyRooms()
{
    return L.rooms;
}

bool LobbyListed()
{
    return L.listed;
}

void LobbyRefresh()
{
    L.lastList = {};
}

uint32_t LobbyCodeFrom(const std::string& text)
{
    uint32_t code = 0;
    std::memcpy(&code, text.data(), std::min<size_t>(4, text.size()));
    return code;
}

void LobbyJoinCode(uint32_t code)
{
    if (L.phase != LobbyPhase::Browsing) {
        return;
    }
    L.code = code;
    L.phase = LobbyPhase::Searching;
    L.lastList = {};
    MenuLog("joining %s", CodeText(code).c_str());
}

std::string LobbyCodeText(uint32_t code)
{
    return CodeText(code);
}

void LobbyLeave()
{
    if (L.sock >= 0 && L.code && L.phase == LobbyPhase::InRoom) {
        SendCode(kLeave);
    }
    Reset();
}

bool LobbyStart()
{
    if (L.phase != LobbyPhase::InRoom || L.slot != 0 || LobbyPlayers() < 2) {
        return false;
    }
    if (!EveryoneHasSave()) {
        MenuLog("not everyone has the save yet");
        return false;
    }
    SendCode(kStart);
    return true;
}

LobbyNote LobbyTakeNote()
{
    const LobbyNote n = L.note;
    L.note = LobbyNote::None;
    return n;
}

LobbyPhase LobbyCurrentPhase()
{
    return L.phase;
}

uint32_t LobbyPlayers()
{
    uint32_t n = 0;
    for (const Member& m : L.members) {
        n += m.present ? 1 : 0;
    }
    return n;
}

uint32_t LobbyReady()
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (!m.present) {
            continue;
        }
        if (i == L.slot) {
            ++n;
        } else if (m.reachable && (L.slot != 0 || i == 0 || m.acked >= L.saveTotal)) {
            ++n;
        }
    }
    return n;
}

bool LobbyIsHost()
{
    return L.slot == 0 && (L.phase == LobbyPhase::Hosting || L.phase == LobbyPhase::InRoom);
}

std::string LobbyCode()
{
    return L.code ? CodeText(L.code) : "";
}

void LobbyPoll()
{
    if (L.sock < 0 || L.phase == LobbyPhase::Idle) {
        return;
    }
    Receive();
    for (std::vector<uint8_t> reply; L.https && L.phase != LobbyPhase::Idle && HttpsTake(reply);) {
        L.lastMm = Clock::now();
        OnMm(reply.data(), reply.size());
    }
    if (L.phase == LobbyPhase::Idle) {
        return;
    }
    const auto now = Clock::now();
    AskStun(now);
    if (now - L.lastMm > kMmSilence) {
        MenuLog("matchmaker went quiet");
        const bool guest = L.phase == LobbyPhase::InRoom && L.slot != 0;
        Reset();
        L.note = guest ? LobbyNote::HostLeft : LobbyNote::Lost;
        return;
    }
    // waits for our public address
    const bool ready = !L.https || L.pub.sin_port;
    if (L.phase == LobbyPhase::Hosting) {
        if (ready && now - L.lastList > kHostRetry) {
            L.lastList = now;
            SendHost();
        }
        return;
    }
    if (L.phase == LobbyPhase::Browsing) {
        if (now - L.lastList > kListEvery) {
            L.lastList = now;
            SendMm(MmHeader(kList));
        }
        return;
    }
    if (L.phase == LobbyPhase::Searching) {
        if (ready && now - L.lastList > std::chrono::milliseconds(1000)) {
            L.lastList = now;
            SendJoin();
        }
        return;
    }
    if (L.phase != LobbyPhase::InRoom) {
        return;
    }
    if (now - L.lastKeep > (L.sessionDelay ? kKeepaliveReady : LobbyPlayers() < 2 ? kKeepaliveAlone : kKeepalive)) {
        L.lastKeep = now;
        SendJoin();
    }
    // the later slot makes room
    for (uint32_t i = 0; i < L.slot; ++i) {
        const Member& m = L.members[i];
        if (m.present && !m.heard.sin_port && !L.started && now - m.joinedAt > kUnreachable) {
            MenuLog("no way through to player %u", i + 1);
            LobbyLeave();
            L.note = LobbyNote::Unreachable;
            return;
        }
    }
    for (uint32_t i = 0; i < 4 && !L.https; ++i) {
        Member& m = L.members[i];
        if (!m.present || i == L.slot || m.direct || m.relay.sin_port || now - m.joinedAt < kRelayAfter
            || now - m.relayAsked < kRelayAskEvery) {
            continue;
        }
        m.relayAsked = now;
        auto b = MmHeader(kRelay);
        Put32(b, L.code);
        b.push_back(static_cast<uint8_t>(L.slot));
        b.push_back(static_cast<uint8_t>(i));
        SendMm(b);
    }
    if (L.https) {
        AskTurn(now);
    }
    if (now - L.lastPunch > kPunchEvery) {
        L.lastPunch = now;
        Punch();
    }
    if (L.slot != 0) {
        GuestMods();
    }
    if (L.slot == 0) {
        UploadSave();
        HostMods();
        // lock once the save is out, unlock if the room changes
        const bool settled = LobbyPlayers() >= 2 && EveryoneHasSave() && EnoughPings() && EveryoneHasMods();
        if (!settled && L.sessionDelay && !L.started) {
            L.sessionDelay = 0;
        } else if (settled && !L.sessionDelay) {
            const uint32_t rtt = WorstRtt();
            L.sessionDelay = DelayFor(rtt);
            MenuLog("worst ping %u ms, delay %u", rtt, L.sessionDelay);
            WarnMods();
        }
    }
}

bool EveryoneHasDelay()
{
    for (uint32_t i = 1; i < 4; ++i) {
        const Member& m = L.members[i];
        if (m.present && (m.ackedDelay != L.sessionDelay || m.modsReady != ModsHash())) {
            return false;
        }
    }
    return true;
}

bool LobbyCanStart()
{
    return L.phase == LobbyPhase::InRoom && L.slot == 0 && !L.started && LobbyPlayers() >= 2 && EveryoneHasSave()
        && L.sessionDelay && EveryoneHasDelay();
}

bool LobbyShouldRestart()
{
    return L.phase == LobbyPhase::InRoom && L.started && L.sessionDelay && (L.slot == 0 || (L.saveDone && ModsReady()));
}

std::vector<std::string> LobbyNames()
{
    std::vector<std::string> out;
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (!m.present) {
            continue;
        }
        if (i == L.slot) {
            out.push_back(L.name);
        } else if (m.reachable && Clock::now() - m.lastHello > kHelloStale) {
            continue;
        } else {
            out.push_back(m.name.empty() ? "Player " + std::to_string(i + 1) : m.name);
        }
    }
    return out;
}

// window close: leave now, don't wait for timeouts
void LobbyOnExit()
{
    SaveBack();
    if (L.sock < 0 || L.phase != LobbyPhase::InRoom || !L.code) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        Punch(kHelloBye);
        if (!L.https || i == 0) {
            SendCode(kLeave);
        }
    }
    if (L.https) {
        HttpsFlush(500);
    }
}

std::vector<int> LobbyPings()
{
    std::vector<int> out;
    for (uint32_t i = 0; i < 4; ++i) {
        const Member& m = L.members[i];
        if (!m.present) {
            continue;
        }
        if (i != L.slot && m.reachable && Clock::now() - m.lastHello > kHelloStale) {
            continue;
        }
        const uint32_t n = std::min(m.samples, kRttKeep);
        if (i == L.slot || !n) {
            out.push_back(-1);
            continue;
        }
        // median of recent pings
        std::array<uint32_t, kRttKeep> v = m.rtt;
        std::nth_element(v.begin(), v.begin() + n / 2, v.begin() + n);
        out.push_back(static_cast<int>(v[n / 2]));
    }
    return out;
}

std::string JoinNames()
{
    std::string out;
    for (const std::string& n : LobbyNames()) {
        if (!out.empty()) {
            out += '\t';
        }
        out += n;
    }
    return out;
}

const LobbyAsk* LobbyQuestion()
{
    return L.asking ? &L.ask : nullptr;
}

void LobbyAnswer(bool yes)
{
    if (!L.asking) {
        return;
    }
    if (L.askRoom) {
        LobbyDropAsk();
        LobbyHost(yes);
        return;
    }
    L.asking = false;
    ++L.ask.serial;
    if (L.slot == 0) {
        MenuLog(yes ? "playing without unchecked mods" : "mods stay on");
        if (yes) {
            L.dropCode = true;
            L.mods = ModText(RunningMods(false));
            L.sessionDelay = 0;
        }
        return;
    }
    MenuLog(yes ? "said yes to the mods" : "said no to the mods");
    if (!yes) {
        L.turnedDown = L.mods;
        return;
    }
    if (L.askList == L.mods) {
        L.agreed.insert(L.askKeys.begin(), L.askKeys.end());
    }
}

// room button while a no is standing
bool LobbyAskAgain()
{
    if (L.phase != LobbyPhase::InRoom || L.asking) {
        return false;
    }
    if (L.slot != 0) {
        const bool again = !L.turnedDown.empty();
        L.turnedDown.clear();
        return again;
    }
    bool again = false;
    for (Member& m : L.members) {
        again |= m.present && m.saidNo && m.askedHost;
        m.askedHost = false;
    }
    return again;
}

int LobbyModPercent()
{
    if (L.phase != LobbyPhase::InRoom || L.slot == 0 || L.getting.hash.empty()) {
        return -1;
    }
    return L.blobTotal ? static_cast<int>(uint64_t(L.blobNext) * kModChunk * 100 / (uint64_t(L.blobTotal) + kModChunk)) : 0;
}
