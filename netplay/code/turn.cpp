#include "turn.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

void MenuLog(const char* fmt, ...);

namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::vector<uint8_t>;
using Id = std::array<uint8_t, 12>;

constexpr uint16_t kAllocate = 0x003;
constexpr uint16_t kRefresh = 0x004;
constexpr uint16_t kPermit = 0x008;
constexpr uint16_t kSend = 0x016;
constexpr uint16_t kData = 0x017;
constexpr uint16_t kOk = 0x100;
constexpr uint16_t kFail = 0x110;

constexpr uint16_t kAttrUser = 0x006;
constexpr uint16_t kAttrIntegrity = 0x008;
constexpr uint16_t kAttrError = 0x009;
constexpr uint16_t kAttrLifetime = 0x00D;
constexpr uint16_t kAttrPeer = 0x012;
constexpr uint16_t kAttrData = 0x013;
constexpr uint16_t kAttrRealm = 0x014;
constexpr uint16_t kAttrNonce = 0x015;
constexpr uint16_t kAttrRelayed = 0x016;
constexpr uint16_t kAttrTransport = 0x019;

constexpr uint8_t kCookie[4] = {0x21, 0x12, 0xA4, 0x42};
constexpr size_t kHeader = 20;
constexpr auto kAskEvery = std::chrono::milliseconds(500);
// allocations last 10 minutes, permissions 5
constexpr auto kRefreshEvery = std::chrono::minutes(3);
constexpr auto kPermitEvery = std::chrono::minutes(2);
constexpr uint32_t kLifetime = 600;

struct Ask {
    Id id{};
    Clock::time_point next{};
};

struct Turn {
    bool active = false;
    bool used = false;
    bool ready = false;
    sockaddr_in server{};
    sockaddr_in relay{};
    std::string user;
    std::string pass;
    std::string realm;
    std::string nonce;
    Ask alloc;
    // by ip
    std::map<uint32_t, Ask> peers;
};
Turn T;

uint32_t Rol(uint32_t v, int n)
{
    return (v << n) | (v >> (32 - n));
}

// 64 byte blocks, padded, length at the end
Bytes Padded(Bytes m, bool big)
{
    const uint64_t bits = m.size() * 8;
    m.push_back(0x80);
    while (m.size() % 64 != 56) {
        m.push_back(0);
    }
    for (int i = 0; i < 8; ++i) {
        m.push_back(static_cast<uint8_t>(bits >> (8 * (big ? 7 - i : i))));
    }
    return m;
}

Bytes Md5(const std::string& text)
{
    static const int kShift[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
    static const uint32_t kSine[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    const Bytes m = Padded(Bytes(text.begin(), text.end()), false);
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[16];
        for (int i = 0; i < 16; ++i) {
            const uint8_t* p = &m[at + i * 4];
            w[i] = p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 64; ++i) {
            uint32_t f;
            int g;
            if (i < 16) {
                f = (b & c) | (~b & d);
                g = i;
            } else if (i < 32) {
                f = (d & b) | (~d & c);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = b ^ c ^ d;
                g = (3 * i + 5) % 16;
            } else {
                f = c ^ (b | ~d);
                g = (7 * i) % 16;
            }
            const uint32_t next = b + Rol(a + f + kSine[i] + w[g], kShift[i / 16 * 4 + i % 4]);
            a = d;
            d = c;
            c = b;
            b = next;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
    }
    Bytes out;
    for (const uint32_t v : h) {
        for (int i = 0; i < 4; ++i) {
            out.push_back(static_cast<uint8_t>(v >> (i * 8)));
        }
    }
    return out;
}

Bytes Sha1(const Bytes& in)
{
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    const Bytes m = Padded(in, true);
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) {
            const uint8_t* p = &m[at + i * 4];
            w[i] = (static_cast<uint32_t>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            const uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 || i >= 60 ? b ^ c ^ d : (b & c) | (b & d) | (c & d);
            const uint32_t k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
            const uint32_t next = Rol(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = Rol(b, 30);
            b = a;
            a = next;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    Bytes out;
    for (const uint32_t v : h) {
        for (int i = 3; i >= 0; --i) {
            out.push_back(static_cast<uint8_t>(v >> (i * 8)));
        }
    }
    return out;
}

// key fits one block
Bytes HmacSha1(Bytes key, const Bytes& m)
{
    key.resize(64);
    Bytes in(64);
    Bytes out(64);
    for (size_t i = 0; i < 64; ++i) {
        in[i] = key[i] ^ 0x36;
        out[i] = key[i] ^ 0x5C;
    }
    in.insert(in.end(), m.begin(), m.end());
    const Bytes h = Sha1(in);
    out.insert(out.end(), h.begin(), h.end());
    return Sha1(out);
}

void Put16(Bytes& b, size_t v)
{
    b.push_back(static_cast<uint8_t>(v >> 8));
    b.push_back(static_cast<uint8_t>(v));
}

size_t Get16(const uint8_t* p)
{
    return static_cast<size_t>((p[0] << 8) | p[1]);
}

void Attr(Bytes& b, uint16_t type, const void* data, size_t n)
{
    Put16(b, type);
    Put16(b, n);
    const uint8_t* p = static_cast<const uint8_t*>(data);
    b.insert(b.end(), p, p + n);
    b.resize((b.size() + 3) & ~size_t{3});
}

void Attr32(Bytes& b, uint16_t type, uint32_t v)
{
    const uint8_t be[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)};
    Attr(b, type, be, 4);
}

// xor with the cookie, both ways
void FlipAddr(uint8_t* v)
{
    v[2] ^= kCookie[0];
    v[3] ^= kCookie[1];
    for (int i = 0; i < 4; ++i) {
        v[4 + i] ^= kCookie[i];
    }
}

void AttrPeer(Bytes& b, uint32_t ip, uint16_t port)
{
    uint8_t v[8] = {0, 1};
    std::memcpy(v + 2, &port, 2);
    std::memcpy(v + 4, &ip, 4);
    FlipAddr(v);
    Attr(b, kAttrPeer, v, 8);
}

Id NewId()
{
    static std::random_device random;
    Id id;
    for (uint8_t& v : id) {
        v = static_cast<uint8_t>(random());
    }
    return id;
}

Bytes Header(uint16_t type, const Id& id)
{
    Bytes b;
    Put16(b, type);
    Put16(b, 0);
    b.insert(b.end(), kCookie, kCookie + 4);
    b.insert(b.end(), id.begin(), id.end());
    return b;
}

void SetLength(Bytes& b, size_t extra = 0)
{
    const size_t n = b.size() - kHeader + extra;
    b[2] = static_cast<uint8_t>(n >> 8);
    b[3] = static_cast<uint8_t>(n);
}

void Out(int sock, const Bytes& b)
{
    sendto(sock, reinterpret_cast<const char*>(b.data()), static_cast<int>(b.size()), 0,
           reinterpret_cast<const sockaddr*>(&T.server), sizeof(T.server));
}

// first ask goes out bare, the answer brings realm and nonce
void Signed(int sock, Bytes b)
{
    if (!T.nonce.empty()) {
        Attr(b, kAttrUser, T.user.data(), T.user.size());
        Attr(b, kAttrRealm, T.realm.data(), T.realm.size());
        Attr(b, kAttrNonce, T.nonce.data(), T.nonce.size());
        SetLength(b, 24);
        const Bytes mac = HmacSha1(Md5(T.user + ":" + T.realm + ":" + T.pass), b);
        Attr(b, kAttrIntegrity, mac.data(), mac.size());
    }
    SetLength(b);
    Out(sock, b);
}

bool Find(const uint8_t* p, size_t n, uint16_t type, const uint8_t*& v, size_t& size)
{
    for (size_t at = kHeader; at + 4 <= n;) {
        size = Get16(p + at + 2);
        if (at + 4 + size > n) {
            return false;
        }
        if (Get16(p + at) == type) {
            v = p + at + 4;
            return true;
        }
        at += 4 + ((size + 3) & ~size_t{3});
    }
    return false;
}

bool FindAddr(const uint8_t* p, size_t n, uint16_t type, sockaddr_in& out)
{
    const uint8_t* v = nullptr;
    size_t size = 0;
    if (!Find(p, n, type, v, size) || size < 8 || v[1] != 1) {
        return false;
    }
    uint8_t a[8];
    std::memcpy(a, v, 8);
    FlipAddr(a);
    out = {};
    out.sin_family = AF_INET;
    std::memcpy(&out.sin_port, a + 2, 2);
    std::memcpy(&out.sin_addr.s_addr, a + 4, 4);
    return true;
}

// error code, 0 = none. takes a new nonce along
int Error(const uint8_t* p, size_t n)
{
    const uint8_t* v = nullptr;
    size_t size = 0;
    const int code = Find(p, n, kAttrError, v, size) && size >= 4 ? (v[2] & 7) * 100 + v[3] : 0;
    if (code == 401 || code == 438) {
        if (Find(p, n, kAttrNonce, v, size)) {
            T.nonce.assign(reinterpret_cast<const char*>(v), size);
        }
        if (Find(p, n, kAttrRealm, v, size)) {
            T.realm.assign(reinterpret_cast<const char*>(v), size);
        }
    }
    return code;
}

void Answer(const uint8_t* p, size_t n)
{
    const size_t type = Get16(p);
    Id id;
    std::memcpy(id.data(), p + 8, id.size());
    const bool ok = (type & 0x110) == kOk;
    const auto now = Clock::now();
    if (id == T.alloc.id) {
        const bool first = T.nonce.empty();
        const int code = ok ? 0 : Error(p, n);
        T.alloc.id = NewId();
        if (!ok && (code == 438 || (code == 401 && first))) {
            T.alloc.next = {};
        } else if (!ok) {
            MenuLog("relay said no (%d)", code);
            T.active = false;
            T.ready = false;
        } else {
            if (type == (kAllocate | kOk) && FindAddr(p, n, kAttrRelayed, T.relay)) {
                T.ready = true;
                MenuLog("relay is up");
            }
            T.alloc.next = now + kRefreshEvery;
        }
        return;
    }
    for (auto& [ip, ask] : T.peers) {
        if (id != ask.id) {
            continue;
        }
        const int code = ok ? 0 : Error(p, n);
        ask.id = NewId();
        ask.next = ok ? now + kPermitEvery : code == 438 ? Clock::time_point{} : now + kAskEvery;
        if (!ok && code != 438) {
            MenuLog("relay won't let a player in (%d)", code);
        }
        return;
    }
}

} // namespace

bool ViaTurn(const sockaddr_in& a)
{
    return a.sin_zero[0] == 1;
}

void MarkTurn(sockaddr_in& a)
{
    a.sin_zero[0] = 1;
}

void TurnStart(const sockaddr_in& server, const std::string& user, const std::string& pass)
{
    T = {};
    T.active = true;
    T.used = true;
    T.server = server;
    T.user = user;
    T.pass = pass;
    T.alloc.id = NewId();
}

bool TurnActive()
{
    return T.active;
}

bool TurnUsed()
{
    return T.used;
}

void TurnForget()
{
    T = {};
}

void TurnTick(int sock)
{
    if (!T.active) {
        return;
    }
    const auto now = Clock::now();
    if (now >= T.alloc.next) {
        T.alloc.next = now + kAskEvery;
        Bytes b = Header(T.ready ? kRefresh : kAllocate, T.alloc.id);
        if (!T.ready) {
            Attr32(b, kAttrTransport, 17u << 24);
        }
        Attr32(b, kAttrLifetime, kLifetime);
        Signed(sock, std::move(b));
    }
    for (auto& [ip, ask] : T.peers) {
        if (!T.ready || now < ask.next) {
            continue;
        }
        ask.next = now + kAskEvery;
        Bytes b = Header(kPermit, ask.id);
        AttrPeer(b, ip, 0);
        Signed(sock, std::move(b));
    }
}

bool TurnAddress(sockaddr_in& out)
{
    out = T.relay;
    return T.active && T.ready;
}

void TurnPermit(const sockaddr_in& peer)
{
    if (T.active && !T.peers.count(peer.sin_addr.s_addr)) {
        T.peers[peer.sin_addr.s_addr].id = NewId();
    }
}

void TurnSend(int sock, const sockaddr_in& to, const uint8_t* data, size_t n)
{
    if (!T.active || !T.ready) {
        return;
    }
    static const Id id = NewId();
    Bytes b = Header(kSend, id);
    AttrPeer(b, to.sin_addr.s_addr, to.sin_port);
    Attr(b, kAttrData, data, n);
    SetLength(b);
    Out(sock, b);
}

bool TurnTake(uint8_t* buf, size_t& n, sockaddr_in& from)
{
    if (!T.active || from.sin_addr.s_addr != T.server.sin_addr.s_addr || from.sin_port != T.server.sin_port
        || n < kHeader || std::memcmp(buf + 4, kCookie, 4) != 0) {
        return false;
    }
    const size_t type = Get16(buf);
    if (type != kData) {
        Answer(buf, n);
        n = 0;
        return true;
    }
    const uint8_t* v = nullptr;
    size_t size = 0;
    if (!FindAddr(buf, n, kAttrPeer, from) || !Find(buf, n, kAttrData, v, size)) {
        n = 0;
        return true;
    }
    MarkTurn(from);
    std::memmove(buf, v, size);
    n = size;
    return true;
}

void TurnClose(int sock)
{
    if (T.active && T.ready) {
        Bytes b = Header(kRefresh, NewId());
        Attr32(b, kAttrLifetime, 0);
        Signed(sock, std::move(b));
    }
    T.active = false;
    T.ready = false;
}

std::string TurnSave()
{
    if (!T.active || !T.ready) {
        return "";
    }
    char ip[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &T.server.sin_addr, ip, sizeof(ip));
    std::string out = std::string(ip) + "\t" + std::to_string(ntohs(T.server.sin_port)) + "\t" + T.user + "\t" + T.pass
        + "\t" + T.realm + "\t" + T.nonce;
    for (const auto& [peer, ask] : T.peers) {
        out += "\t" + std::to_string(peer);
    }
    return out;
}

void TurnLoad(const std::string& text)
{
    std::vector<std::string> v;
    std::istringstream in(text);
    for (std::string one; std::getline(in, one, '\t');) {
        v.push_back(one);
    }
    sockaddr_in server{};
    server.sin_family = AF_INET;
    if (v.size() < 6 || inet_pton(AF_INET, v[0].c_str(), &server.sin_addr) != 1) {
        return;
    }
    server.sin_port = htons(static_cast<uint16_t>(std::strtoul(v[1].c_str(), nullptr, 10)));
    TurnStart(server, v[2], v[3]);
    T.realm = v[4];
    T.nonce = v[5];
    T.ready = true;
    for (size_t i = 6; i < v.size(); ++i) {
        T.peers[static_cast<uint32_t>(std::strtoul(v[i].c_str(), nullptr, 10))].id = NewId();
    }
}
