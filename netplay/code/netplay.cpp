// lockstep p2p netplay
// netplay.txt: slot, peers, delay
// env DREAMBOUND_NET_SLOT / _PEERS / _DELAY override

#include "wc_mod_api.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SockLen = int;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SockLen = socklen_t;
#endif

void MenuInstall();
void PatchFiles(const char* root);
void LobbyInit(const char* root, const char* version);
void LobbyErrorRelaunch(bool showLater);
void LobbyOnExit();
#include "lobby.h"
#include "netplay_api.h"
#include "seal.h"
#include "turn.h"
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kMagic = 0x44424e50; // DBNP
constexpr uint8_t kVersion = 1;
constexpr uint32_t kSlots = 4;
constexpr uint32_t kRing = 256;
constexpr uint32_t kMaxSend = 32;
constexpr uint32_t kHashWindow = 60;
constexpr size_t kInputBytes = 10;
constexpr size_t kHeader = 28;

const WcModApi* api = nullptr;

void Log(const char* fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    api->log("netplay", buf);
}

std::array<uint32_t, 8> Unset()
{
    std::array<uint32_t, 8> a;
    a.fill(UINT32_MAX);
    return a;
}

struct Peer {
    sockaddr_storage addr{};
    SockLen addrLen = 0;
    PairKey key{};
    // next frame needed from them
    uint32_t have = 0;
    // next frame they need from us
    uint32_t acked = 0;
    std::array<WcInput, kRing> inputs{};
    std::array<uint64_t, 8> hashes{};
    std::array<uint32_t, 8> hashWindow = Unset();
    uint32_t checked = UINT32_MAX;
    bool heard = false;
};

struct State {
    int sock = -1;
    uint32_t slot = 0;
    uint32_t players = 0;
    // every packet signed
    bool keyed = false;
    uint32_t delay = 3;
    uint32_t frame = 0;
    std::array<Peer, kSlots> peers{};
    std::array<uint64_t, 8> hashes{};
    std::array<uint32_t, 8> hashWindow = Unset();
    uint64_t rolling = 0;
    bool desynced = false;
    Clock::time_point lastSend{};
    std::string root;
    // peer gone: game's own disconnect menu, our text
    // lockstep running this boot
    bool active = false;
    bool lost = false;
    bool menuSeen = false;
    Clock::time_point lostAt{};
    uint16_t lostButtons = 0;
    uint32_t text = 0;  // guest wchar buffers
    uint32_t blank = 0;
    // our ConfirmWindow inside the disconnect menu
    uint32_t scratch = 0;
    uint32_t window = 0;
    bool waiting = false;
    Clock::time_point menuAt{};
    // bye packet seen
    bool peerLeft = false;
};
State g;

void PutInput(uint8_t* p, const WcInput& in)
{
    p[0] = static_cast<uint8_t>(in.buttons >> 8);
    p[1] = static_cast<uint8_t>(in.buttons);
    p[2] = in.present;
    p[3] = in.shake;
    p[4] = in.pointer;
    p[5] = in.pad;
    p[6] = static_cast<uint8_t>(static_cast<uint16_t>(in.pointer_x) >> 8);
    p[7] = static_cast<uint8_t>(static_cast<uint16_t>(in.pointer_x));
    p[8] = static_cast<uint8_t>(static_cast<uint16_t>(in.pointer_y) >> 8);
    p[9] = static_cast<uint8_t>(static_cast<uint16_t>(in.pointer_y));
}

WcInput GetInput(const uint8_t* p)
{
    WcInput in{};
    in.buttons = static_cast<uint16_t>((p[0] << 8) | p[1]);
    in.present = p[2];
    in.shake = p[3];
    in.pointer = p[4];
    in.pad = p[5];
    in.pointer_x = static_cast<int16_t>((p[6] << 8) | p[7]);
    in.pointer_y = static_cast<int16_t>((p[8] << 8) | p[9]);
    return in;
}

void Put32(std::vector<uint8_t>& b, uint32_t v)
{
    for (int i = 3; i >= 0; --i) {
        b.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
}

uint32_t Get32(const uint8_t* p)
{
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

bool ParseAddr(const std::string& text, sockaddr_storage& out, SockLen& len)
{
    // through our relay
    if (text.rfind("turn:", 0) == 0) {
        if (!ParseAddr(text.substr(5), out, len) || out.ss_family != AF_INET) {
            return false;
        }
        MarkTurn(reinterpret_cast<sockaddr_in&>(out));
        return true;
    }
    const size_t colon = text.rfind(':');
    if (colon == std::string::npos) {
        return false;
    }
    std::string host = text.substr(0, colon);
    if (host.size() > 1 && host.front() == '[' && host.back() == ']') {
        host = host.substr(1, host.size() - 2);
    }
    const std::string port = text.substr(colon + 1);
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    addrinfo* res = nullptr;
    const int error = getaddrinfo(host.c_str(), port.c_str(), &hints, &res);
    if (error != 0 || !res) {
#ifdef _WIN32
        Log("getaddrinfo(%s): %d (WSA %d)", text.c_str(), error, WSAGetLastError());
#else
        Log("getaddrinfo(%s): %s", text.c_str(), gai_strerror(error));
#endif
        return false;
    }
    if (res->ai_addrlen > sizeof(out) ||
        (res->ai_family != AF_INET && res->ai_family != AF_INET6)) {
        freeaddrinfo(res);
        Log("unsupported peer address: %s", text.c_str());
        return false;
    }
    std::memcpy(&out, res->ai_addr, res->ai_addrlen);
    len = static_cast<SockLen>(res->ai_addrlen);
    freeaddrinfo(res);
    return true;
}

uint16_t PortOf(const sockaddr_storage& a)
{
    if (a.ss_family == AF_INET6) {
        return ntohs(reinterpret_cast<const sockaddr_in6&>(a).sin6_port);
    }
    return ntohs(reinterpret_cast<const sockaddr_in&>(a).sin_port);
}

bool SameAddr(const sockaddr_storage& a, const sockaddr_storage& b)
{
    if (a.ss_family != b.ss_family || PortOf(a) != PortOf(b)) {
        return false;
    }
    if (a.ss_family == AF_INET6) {
        return std::memcmp(&reinterpret_cast<const sockaddr_in6&>(a).sin6_addr, &reinterpret_cast<const sockaddr_in6&>(b).sin6_addr, 16) == 0;
    }
    return reinterpret_cast<const sockaddr_in&>(a).sin_addr.s_addr == reinterpret_cast<const sockaddr_in&>(b).sin_addr.s_addr;
}

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n\"");
    const size_t b = s.find_last_not_of(" \t\r\n\"");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

std::vector<std::string> Split(const std::string& s)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : s + ",") {
        if (c == ',') {
            cur = Trim(cur);
            if (!cur.empty()) {
                out.push_back(cur);
            }
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

bool Configure(const char* root)
{
    std::string slot;
    std::string peers;
    std::string delay;
    std::ifstream file(std::string(root) + "/netplay.txt");
    for (std::string line; std::getline(file, line);) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key == "slot") {
            slot = value;
        } else if (key == "peers") {
            peers = value;
        } else if (key == "delay") {
            delay = value;
        }
    }
    if (const char* e = std::getenv("DREAMBOUND_NET_SLOT")) {
        slot = e;
    }
    if (const char* e = std::getenv("DREAMBOUND_NET_PEERS")) {
        peers = e;
    }
    if (const char* e = std::getenv("DREAMBOUND_NET_DELAY")) {
        delay = e;
    }
    if (slot.empty() || peers.empty()) {
        Log("no peers set, off");
        return false;
    }
    g.slot = static_cast<uint32_t>(std::atoi(slot.c_str()));
    if (!delay.empty()) {
        g.delay = static_cast<uint32_t>(std::max(1, std::min(30, std::atoi(delay.c_str()))));
    }
    const auto list = Split(peers);
    g.players = static_cast<uint32_t>(std::min<size_t>(list.size(), kSlots));
    if (g.players < 2 || g.slot >= g.players) {
        Log("bad slot/peers, off");
        return false;
    }
    for (uint32_t i = 0; i < g.players; ++i) {
        if (!ParseAddr(list[i], g.peers[i].addr, g.peers[i].addrLen)) {
            Log("peer %u address invalid, off", i + 1);
            return false;
        }
    }
    // set by the lobby, peers typed into netplay.txt have none
    const char* keys = std::getenv("DREAMBOUND_NET_KEYS");
    if (keys && *keys) {
        const auto each = Split(keys);
        for (uint32_t i = 0; i < g.players; ++i) {
            g.peers[i].key = i < each.size() ? KeyFrom(each[i]) : PairKey{};
            if (i != g.slot && !HasKey(g.peers[i].key)) {
                Log("no key for peer %u, off", i + 1);
                return false;
            }
        }
        g.keyed = true;
    } else {
        Log("peers without keys, only their set addresses count");
    }
    return true;
}

bool OpenSocket()
{
    const sockaddr_storage& self = g.peers[g.slot].addr;
    g.sock = static_cast<int>(socket(self.ss_family, SOCK_DGRAM, IPPROTO_UDP));
    if (g.sock < 0) {
        Log("socket failed");
        return false;
    }
    sockaddr_storage bindAddr{};
    SockLen bindLen;
    if (self.ss_family == AF_INET6) {
        auto& a = reinterpret_cast<sockaddr_in6&>(bindAddr);
        a.sin6_family = AF_INET6;
        a.sin6_addr = in6addr_any;
        a.sin6_port = htons(PortOf(self));
        bindLen = sizeof(sockaddr_in6);
    } else {
        auto& a = reinterpret_cast<sockaddr_in&>(bindAddr);
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_ANY);
        a.sin_port = htons(PortOf(self));
        bindLen = sizeof(sockaddr_in);
    }
    if (bind(g.sock, reinterpret_cast<sockaddr*>(&bindAddr), bindLen) != 0) {
        Log("bind port %u failed", PortOf(self));
        return false;
    }
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket(g.sock, FIONBIO, &nb);
#else
    fcntl(g.sock, F_SETFL, fcntl(g.sock, F_GETFL, 0) | O_NONBLOCK);
#endif
    return true;
}

constexpr uint8_t kFlagBye = 1;

void SendTo(uint32_t p, bool bye = false)
{
    Peer& peer = g.peers[p];
    const Peer& me = g.peers[g.slot];
    const uint32_t first = peer.acked;
    const uint32_t count = me.have > first ? std::min(me.have - first, kMaxSend) : 0;
    std::vector<uint8_t> b;
    b.reserve(kHeader + count * kInputBytes);
    Put32(b, kMagic);
    b.push_back(kVersion);
    b.push_back(static_cast<uint8_t>(g.slot));
    b.push_back(static_cast<uint8_t>(count));
    b.push_back(bye ? kFlagBye : 0);
    Put32(b, first);
    Put32(b, peer.have);
    // last finished hash window
    const uint32_t w = g.frame / kHashWindow;
    const uint32_t win = w == 0 ? UINT32_MAX : w - 1;
    const uint64_t h = win == UINT32_MAX ? 0 : g.hashes[win % 8];
    Put32(b, win);
    Put32(b, static_cast<uint32_t>(h >> 32));
    Put32(b, static_cast<uint32_t>(h));
    for (uint32_t f = first; f < first + count; ++f) {
        uint8_t buf[kInputBytes];
        PutInput(buf, me.inputs[f % kRing]);
        b.insert(b.end(), buf, buf + kInputBytes);
    }
    if (g.keyed) {
        Seal(b, peer.key, kSealMatch, g.slot);
    }
    if (peer.addr.ss_family == AF_INET && ViaTurn(reinterpret_cast<const sockaddr_in&>(peer.addr))) {
        TurnSend(g.sock, reinterpret_cast<const sockaddr_in&>(peer.addr), b.data(), b.size());
        return;
    }
    sendto(g.sock, reinterpret_cast<const char*>(b.data()), static_cast<int>(b.size()), 0,
           reinterpret_cast<const sockaddr*>(&peer.addr), peer.addrLen);
}

void SendAll()
{
    for (uint32_t p = 0; p < g.players; ++p) {
        if (p != g.slot) {
            SendTo(p);
        }
    }
    g.lastSend = Clock::now();
    TurnTick(g.sock);
}

// leaving, peers drop us right away
void SendBye()
{
    if (!g.active || g.sock < 0) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        for (uint32_t p = 0; p < g.players; ++p) {
            if (p != g.slot) {
                SendTo(p, true);
            }
        }
    }
    TurnClose(g.sock);
}

void CheckHash(uint32_t p, uint32_t win)
{
    if (g.desynced || win == UINT32_MAX || g.hashWindow[win % 8] != win || g.peers[p].hashWindow[win % 8] != win ||
        g.peers[p].checked == win) {
        return;
    }
    g.peers[p].checked = win;
    if (g.hashes[win % 8] != g.peers[p].hashes[win % 8]) {
        g.desynced = true;
        Log("DESYNC with p%u around frame %u", p + 1, win * kHashWindow);
    } else if (win % 10 == 0) {
        Log("in sync with p%u, frame %u", p + 1, win * kHashWindow);
    }
}

void Receive()
{
    uint8_t buf[2048];
    for (;;) {
        sockaddr_storage from{};
        SockLen fromLen = sizeof(from);
        auto n = recvfrom(g.sock, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                reinterpret_cast<sockaddr*>(&from), &fromLen);
        if (n <= 0) {
            return;
        }
        if (from.ss_family == AF_INET) {
            auto& in = reinterpret_cast<sockaddr_in&>(from);
            std::memset(in.sin_zero, 0, sizeof(in.sin_zero));
            size_t inner = static_cast<size_t>(n);
            if (TurnTake(buf, inner, in)) {
                n = static_cast<int>(inner);
            }
        }
        if (static_cast<size_t>(n) < kHeader || Get32(buf) != kMagic || buf[4] != kVersion) {
            continue;
        }
        const uint32_t p = buf[5];
        const uint32_t count = buf[6];
        if (p >= g.players || p == g.slot) {
            continue;
        }
        size_t size = static_cast<size_t>(n);
        if (g.keyed ? !Unseal(buf, size, g.peers[p].key, kSealMatch, p) : !SameAddr(from, g.peers[p].addr)) {
            continue;
        }
        if (size < kHeader + count * kInputBytes) {
            continue;
        }
        if (buf[7] & kFlagBye) {
            if (!g.peerLeft) {
                Log("p%u left", p + 1);
            }
            g.peerLeft = true;
            continue;
        }
        Peer& peer = g.peers[p];
        // follow nat remaps
        peer.addr = from;
        peer.addrLen = fromLen;
        if (!peer.heard) {
            peer.heard = true;
            Log("connected to p%u", p + 1);
        }
        const uint32_t first = Get32(buf + 8);
        // never past what we have
        peer.acked = std::max(peer.acked, std::min(Get32(buf + 12), g.peers[g.slot].have));
        const uint32_t win = Get32(buf + 16);
        if (win != UINT32_MAX) {
            peer.hashWindow[win % 8] = win;
            peer.hashes[win % 8] = (uint64_t(Get32(buf + 20)) << 32) | Get32(buf + 24);
            CheckHash(p, win);
        }
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t f = first + i;
            if (f != peer.have || f >= g.frame + kRing - 1) {
                continue;
            }
            peer.inputs[f % kRing] = GetInput(buf + kHeader + i * kInputBytes);
            ++peer.have;
        }
    }
}

// 1/60 of guest ram per frame
void HashSlice()
{
    struct Region {
        uint32_t guest;
        uint64_t size;
    };
    static constexpr Region kRegions[] = {{0x80000000u, 24ull << 20}, {0x90000000u, 64ull << 20}};
    constexpr uint64_t kTotal = (24ull << 20) + (64ull << 20);
    constexpr uint64_t kSlice = (kTotal / kHashWindow) & ~7ull;
    const uint32_t k = g.frame % kHashWindow;
    if (k == 0) {
        g.rolling = 0xcbf29ce484222325ull;
    }
    const uint64_t from = k * kSlice;
    const uint64_t to = k + 1 == kHashWindow ? kTotal : from + kSlice;
    uint64_t base = 0;
    uint64_t h = g.rolling;
    for (const Region& r : kRegions) {
        const uint64_t lo = std::max(from, base);
        const uint64_t hi = std::min(to, base + r.size);
        if (lo < hi) {
            const uint8_t* host = api->host_pointer(r.guest);
            if (host) {
                for (uint64_t i = lo - base; i + 8 <= hi - base; i += 8) {
                    // copy protection leftovers, one byte is the start second
                    if (r.guest + i >= 0x80003800u && r.guest + i < 0x80003880u) {
                        continue;
                    }
                    uint64_t w;
                    std::memcpy(&w, host + i, 8);
                    h = (h ^ w) * 0x100000001b3ull;
                    h ^= h >> 29;
                }
            }
        }
        base += r.size;
    }
    g.rolling = h;
    if (k + 1 == kHashWindow) {
        const uint32_t win = g.frame / kHashWindow;
        g.hashes[win % 8] = h;
        g.hashWindow[win % 8] = win;
        for (uint32_t p = 0; p < g.players; ++p) {
            if (p != g.slot) {
                CheckHash(p, win);
            }
        }
    }
}

bool Ready()
{
    for (uint32_t p = 0; p < g.players; ++p) {
        if (g.peers[p].have <= g.frame) {
            return false;
        }
    }
    return true;
}

constexpr uint16_t kTwo = 0x0001;
constexpr uint16_t kA = 0x0008;
constexpr uint32_t kTextCommon = 0x8017E310; // app::Message::TextCommon(label)
constexpr uint32_t kNew = 0x801CC8BC;
// lost: shown before 2 restarts us, else error at the main menu
constexpr auto kMenuWait = std::chrono::seconds(5);

bool GuestStringIs(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        uint8_t c = 0;
        if (!api->read8(at + static_cast<uint32_t>(i), &c) || c != static_cast<uint8_t>(text[i])) {
            return false;
        }
        if (!c) {
            return true;
        }
    }
}

void PutWide(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        api->write16(at + static_cast<uint32_t>(i * 2), static_cast<uint8_t>(text[i]));
        if (!text[i]) {
            break;
        }
    }
}

// HIDErrorMenu text while lost
int OnTextCommon(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (!g.lost) {
        return 1;
    }
    const bool title = GuestStringIs(call->args[0], "DisconnectTitle");
    if (!title && !GuestStringIs(call->args[0], "DisconnectPlayerNum")) {
        return 1;
    }
    if (!g.text) {
        uint32_t size = 256;
        g.text = api->call_guest(cpu, kNew, &size, 1);
        if (!g.text) {
            return 1;
        }
        g.blank = g.text + 240;
        PutWide(g.text, "A communication error has occurred.\n\nPress 2 to return to the title screen.");
        PutWide(g.blank, "");
    }
    api->gpr_set(cpu, 3, title ? g.text : g.blank);
    return 0;
}

// app::HIDErrorMenuImpl: phase +0, Confirm layout +8 (dim + WinN), BatteryWindow +408 under WinN
constexpr uint32_t kHidUpdate = 0x8017D2C0;
constexpr uint32_t kHidConfirm = 8;
constexpr uint32_t kHidBattery = 408;
constexpr uint32_t kLayoutContextCt = 0x801B947C; // (this, archive, name, alloc)
constexpr uint32_t kLayoutCt = 0x801B770C;
constexpr uint32_t kLayoutSetParent = 0x801B8738;
constexpr uint32_t kLayoutPane = 0x801B8408; // (out, this, name)
constexpr uint32_t kLayoutRoot = 0x801B83BC;
constexpr uint32_t kLayoutUpdate = 0x801B86B0;
constexpr uint32_t kPaneVisible = 0x801B9A54;
constexpr uint32_t kPaneSetText = 0x801B9B04;
constexpr uint32_t kPaneAccessorDt = 0x8017D074;
constexpr uint32_t kSceneHeap = 0x801CC79C;       // mem::Memory::sceneHeap
constexpr uint32_t kMemory = 0x808BEDE0 + 12176;  // r13 slot
constexpr uint32_t kStrCommonMain = 0x80763548;   // "common/Main"
constexpr uint32_t kLayoutSize = 400;

uint32_t Guest(WcCpu* cpu, uint32_t fn, std::initializer_list<uint32_t> args)
{
    uint32_t a[8] = {};
    int n = 0;
    for (uint32_t v : args) {
        a[n++] = v;
    }
    return api->call_guest(cpu, fn, a, n);
}

void PutString(uint32_t at, const char* text)
{
    for (size_t i = 0;; ++i) {
        api->write8(at + static_cast<uint32_t>(i), static_cast<uint8_t>(text[i]));
        if (!text[i]) {
            break;
        }
    }
}

// scratch: +0 accessor, +32 context, +160 strings, +256 wide text
constexpr uint32_t kAcc = 0;
constexpr uint32_t kCtx = 32;
constexpr uint32_t kSName = 160;   // "UnlockWindow"
constexpr uint32_t kSWin = 176;    // "WinN"
constexpr uint32_t kSText = 184;   // "ConfirmText"
constexpr uint32_t kSClose = 200;  // "CloseN"
constexpr uint32_t kSBg = 208;     // "BG"
constexpr uint32_t kSOpen = 212;   // "Open"
constexpr uint32_t kSWait = 220;   // "Wait"
constexpr uint32_t kWText = 256;
constexpr uint32_t kLayoutPlay = 0x801B858C;
constexpr uint32_t kLayoutAnimEnd = 0x801B8718;
// title popup waits 75 frames for A
constexpr auto kPressDelay = std::chrono::milliseconds(1250);

void SetPane(WcCpu* cpu, uint32_t layout, uint32_t name, int visible, uint32_t wtext)
{
    const uint32_t acc = g.scratch + kAcc;
    Guest(cpu, kLayoutPane, {acc, layout, name});
    if (visible >= 0) {
        Guest(cpu, kPaneVisible, {acc, static_cast<uint32_t>(visible)});
    }
    if (wtext) {
        Guest(cpu, kPaneSetText, {acc, wtext});
    }
    Guest(cpu, kPaneAccessorDt, {acc, 0xFFFFFFFFu});
}

void HideRoot(WcCpu* cpu, uint32_t layout)
{
    const uint32_t acc = g.scratch + kAcc;
    Guest(cpu, kLayoutRoot, {acc, layout});
    Guest(cpu, kPaneVisible, {acc, 0});
    Guest(cpu, kPaneAccessorDt, {acc, 0xFFFFFFFFu});
}

// title menu style window instead of the wii remote one
int OnHidUpdate(WcCpu* cpu, const WcHookCall* call, void*)
{
    if (!g.lost) {
        return 1;
    }
    const uint32_t impl = call->args[0];
    uint32_t phase = 0;
    api->read32(impl, &phase);
    if (phase == 0) {
        return 1;
    }
    if (!g.scratch) {
        uint32_t size = 512;
        g.scratch = api->call_guest(cpu, kNew, &size, 1);
        if (!g.scratch) {
            return 1;
        }
        PutString(g.scratch + kSName, "UnlockWindow");
        PutString(g.scratch + kSBg, "BG");
        PutString(g.scratch + kSOpen, "Open");
        PutString(g.scratch + kSWait, "Wait");
        PutString(g.scratch + kSWin, "WinN");
        PutString(g.scratch + kSText, "ConfirmText");
        PutString(g.scratch + kSClose, "CloseN");
        PutWide(g.scratch + kWText, "A communication error\nhas occurred.");
    }
    if (!g.window) {
        uint32_t memory = 0;
        api->read32(kMemory, &memory);
        const uint32_t alloc = Guest(cpu, kSceneHeap, {memory});
        uint32_t size = kLayoutSize;
        const uint32_t layout = api->call_guest(cpu, kNew, &size, 1);
        if (!alloc || !layout) {
            return 1;
        }
        Guest(cpu, kLayoutContextCt, {g.scratch + kCtx, kStrCommonMain, g.scratch + kSName, alloc});
        Guest(cpu, kLayoutCt, {layout, g.scratch + kCtx});
        const uint32_t acc = g.scratch + kAcc;
        Guest(cpu, kLayoutPane, {acc, impl + kHidConfirm, g.scratch + kSWin});
        Guest(cpu, kLayoutSetParent, {layout, acc});
        Guest(cpu, kPaneAccessorDt, {acc, 0xFFFFFFFFu});
        SetPane(cpu, layout, g.scratch + kSText, -1, g.scratch + kWText);
        SetPane(cpu, layout, g.scratch + kSClose, 0, 0);
        // hid menu dims already
        SetPane(cpu, layout, g.scratch + kSBg, 0, 0);
        Guest(cpu, kLayoutPlay, {layout, g.scratch + kSOpen});
        g.window = layout;
        g.menuAt = Clock::now();
        g.waiting = false;
        Log("communication error window up");
        g.menuSeen = true;
    }
    HideRoot(cpu, impl + kHidBattery);
    Guest(cpu, kLayoutUpdate, {g.window});
    if (!g.waiting && Guest(cpu, kLayoutAnimEnd, {g.window})) {
        Guest(cpu, kLayoutPlay, {g.window, g.scratch + kSWait});
        g.waiting = true;
    }
    return 1;
}

// remote 1 unplugged, game shows its disconnect menu
void LostFrame(const WcInput& local)
{
    const bool press = (local.buttons & (kTwo | kA)) && !(g.lostButtons & (kTwo | kA));
    g.lostButtons = local.buttons;
    for (uint32_t s = 0; s < kSlots; ++s) {
        WcInput in{};
        in.present = (s != 0 && s < g.players) ? 1 : 0;
        api->input_set(static_cast<int>(s), &in);
    }
    if (g.menuSeen && press && Clock::now() - g.menuAt > kPressDelay) {
        SendBye();
        LobbyErrorRelaunch(false);
    } else if (!g.menuSeen && Clock::now() - g.lostAt > kMenuWait) {
        SendBye();
        LobbyErrorRelaunch(true);
    }
    ++g.frame;
}

void OnFrame(void*)
{
    // own input lands delay frames later
    WcInput local{};
    api->input_get(0, &local);
    if (g.lost) {
        LostFrame(local);
        return;
    }
    local.present = 1;
    Peer& me = g.peers[g.slot];
    me.inputs[me.have % kRing] = local;
    ++me.have;

    Receive();
    SendAll();

    const auto stuckSince = Clock::now();
    // first frames wait for everyone to boot
    const auto giveUp = std::chrono::seconds(g.frame < 10 ? 60 : 3);
    auto nextLog = Clock::now() + std::chrono::seconds(2);
    auto nextPump = Clock::now() + std::chrono::milliseconds(100);
    while (!Ready()) {
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        Receive();
        const auto now = Clock::now();
        if (now - g.lastSend > std::chrono::milliseconds(8)) {
            SendAll();
        }
        if (now >= nextPump) {
            nextPump = now + std::chrono::milliseconds(100);
            api->pump_events();
        }
        if (g.peerLeft || now - stuckSince > giveUp) {
            Log("peer gone at frame %u", g.frame);
            g.lost = true;
            g.lostAt = now;
            LostFrame(local);
            return;
        }
        if (now >= nextLog) {
            nextLog = now + std::chrono::seconds(2);
            for (uint32_t p = 0; p < g.players; ++p) {
                if (g.peers[p].have <= g.frame) {
                    Log("waiting for p%u (frame %u)", p + 1, g.frame);
                }
            }
        }
    }

    for (uint32_t s = 0; s < kSlots; ++s) {
        const WcInput none{};
        api->input_set(static_cast<int>(s), s < g.players ? &g.peers[s].inputs[g.frame % kRing] : &none);
    }
    if (const char* d = std::getenv("DREAMBOUND_NET_DUMP")) {
        for (const auto& f : Split(d)) {
            if (static_cast<uint32_t>(std::atoi(f.c_str())) != g.frame) {
                continue;
            }
            char path[512];
            std::snprintf(path, sizeof(path), "%s/dump_p%u_f%u.bin", g.root.c_str(), g.slot + 1, g.frame);
            if (FILE* out = std::fopen(path, "wb")) {
                std::fwrite(api->host_pointer(0x80000000u), 1, 24u << 20, out);
                std::fwrite(api->host_pointer(0x90000000u), 1, 64u << 20, out);
                std::fclose(out);
                Log("dumped %s", path);
            }
        }
    }
    HashSlice();
    ++g.frame;
}

} // namespace

const WcModApi* g_api = nullptr;

bool NetplayActive()
{
    return g.active && !g.lost;
}

void MenuLog(const char* fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    g_api->log("netplay", buf);
}


// netplay.info for other mods
int NetplayInfoExport(NetplayInfo* out)
{
    if (!out || out->size < sizeof(NetplayInfo)) {
        return 0;
    }
    *out = NetplayInfo{};
    out->size = sizeof(NetplayInfo);
    std::vector<std::string> names;
    std::string room;
    if (NetplayActive()) {
        out->phase = NETPLAY_SESSION;
        out->self = g.slot;
        out->players = g.players;
        const char* r = std::getenv("DREAMBOUND_NET_ROOM");
        room = r ? r : "";
        std::string cur;
        for (const char* p = std::getenv("DREAMBOUND_NET_NAMES"); p && *p; ++p) {
            if (*p == '\t') {
                names.push_back(cur);
                cur.clear();
            } else {
                cur += *p;
            }
        }
        if (!cur.empty()) {
            names.push_back(cur);
        }
    } else if (LobbyCurrentPhase() == LobbyPhase::InRoom) {
        out->phase = NETPLAY_LOBBY;
        out->self = 0xFF;
        names = LobbyNames();
        out->players = static_cast<uint32_t>(names.size());
        // discord would show it to everyone
        room = LobbyPrivate() ? "private" : LobbyCode();
    } else {
        return 1;
    }
    std::snprintf(out->room, sizeof(out->room), "%s", room.c_str());
    for (size_t i = 0; i < names.size() && i < 4; ++i) {
        std::snprintf(out->names[i], sizeof(out->names[i]), "%s", names[i].c_str());
    }
    return 1;
}

extern "C" WC_MOD_EXPORT int wc_mod_init(const WcModApi* modApi, const WcModInfo* info)
{
    api = modApi;
    g_api = modApi;
    if (api->size < sizeof(WcModApi)) {
        api->log("netplay", "runtime too old");
        return 1;
    }
    PatchFiles(info->root);
    LobbyInit(info->root, info->version);
    api->export_fn(info, "netplay.info", reinterpret_cast<void*>(&NetplayInfoExport));
    MenuInstall();
#ifdef _WIN32
    WSADATA wsa{};
    const int winsockResult = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (winsockResult != 0) {
        Log("Winsock initialization failed (%d)", winsockResult);
        return 1;
    }
#endif
    g.root = info->root;
    if (const char* turn = std::getenv("DREAMBOUND_NET_TURN")) {
        TurnLoad(turn);
    }
    if (!Configure(info->root) || !OpenSocket()) {
        return 0;
    }
    if (!api->deterministic_enable()) {
        Log("can't enable deterministic mode, off");
        return 0;
    }
    // first frames neutral, all present
    for (uint32_t p = 0; p < g.players; ++p) {
        for (uint32_t f = 0; f < g.delay; ++f) {
            WcInput in{};
            in.present = 1;
            g.peers[p].inputs[f % kRing] = in;
        }
        g.peers[p].have = g.delay;
    }
    api->frame_hook_add(OnFrame, nullptr);
    api->hook_add(kTextCommon, WC_HOOK_PRE, OnTextCommon, nullptr, 0);
    api->hook_add(kHidUpdate, WC_HOOK_PRE, OnHidUpdate, nullptr, 0);
    g.active = true;
    Log("lockstep p%u of %u, delay %u, port %u", g.slot + 1, g.players, g.delay, PortOf(g.peers[g.slot].addr));
    return 0;
}

// window close, runtime skips atexit
extern "C" WC_MOD_EXPORT void wc_mod_exit()
{
    SendBye();
    LobbyOnExit();
}
