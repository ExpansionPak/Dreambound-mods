#pragma once

// sha256, and signed packets between two players

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

class Sha256 {
public:
    void Add(const void* data, size_t n)
    {
        const auto* p = static_cast<const uint8_t*>(data);
        total_ += n;
        while (n) {
            const size_t take = std::min(n, block_.size() - used_);
            std::memcpy(block_.data() + used_, p, take);
            used_ += take;
            p += take;
            n -= take;
            if (used_ == block_.size()) {
                Block();
                used_ = 0;
            }
        }
    }

    std::array<uint8_t, 32> Sum()
    {
        const uint64_t bits = total_ * 8;
        const uint8_t one = 0x80;
        Add(&one, 1);
        const uint8_t zero = 0;
        while (used_ != 56) {
            Add(&zero, 1);
        }
        uint8_t len[8];
        for (int i = 0; i < 8; ++i) {
            len[i] = static_cast<uint8_t>(bits >> (56 - i * 8));
        }
        Add(len, 8);
        std::array<uint8_t, 32> out;
        for (size_t i = 0; i < out.size(); ++i) {
            out[i] = static_cast<uint8_t>(h_[i / 4] >> (24 - i % 4 * 8));
        }
        return out;
    }

    std::string Hex()
    {
        std::string out;
        for (const uint8_t v : Sum()) {
            out += "0123456789abcdef"[v >> 4];
            out += "0123456789abcdef"[v & 15];
        }
        return out;
    }

private:
    static uint32_t Rot(uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }

    void Block()
    {
        static constexpr uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const uint8_t* p = block_.data() + i * 4;
            w[i] = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t a = Rot(w[i - 15], 7) ^ Rot(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t b = Rot(w[i - 2], 17) ^ Rot(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + a + w[i - 7] + b;
        }
        std::array<uint32_t, 8> s = h_;
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = s[7] + (Rot(s[4], 6) ^ Rot(s[4], 11) ^ Rot(s[4], 25))
                              + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
            const uint32_t t2 = (Rot(s[0], 2) ^ Rot(s[0], 13) ^ Rot(s[0], 22))
                              + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s = {t1 + t2, s[0], s[1], s[2], s[3] + t1, s[4], s[5], s[6]};
        }
        for (int i = 0; i < 8; ++i) {
            h_[i] += s[i];
        }
    }

    std::array<uint32_t, 8> h_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                               0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<uint8_t, 64> block_{};
    size_t used_ = 0;
    uint64_t total_ = 0;
};

// from the room server, one per pair of players, all zero = none
using PairKey = std::array<uint8_t, 16>;
constexpr size_t kSealLen = 16;
constexpr uint8_t kSealLobby = 'L';
constexpr uint8_t kSealMatch = 'M';

inline bool HasKey(const PairKey& key)
{
    return std::any_of(key.begin(), key.end(), [](uint8_t v) { return v != 0; });
}

// hmac-sha256 over where, sender's slot, data
inline std::array<uint8_t, 32> SealOf(const PairKey& key, uint8_t where, uint8_t sender, const uint8_t* data, size_t n)
{
    std::array<uint8_t, 64> in;
    std::array<uint8_t, 64> out;
    in.fill(0x36);
    out.fill(0x5C);
    for (size_t i = 0; i < key.size(); ++i) {
        in[i] ^= key[i];
        out[i] ^= key[i];
    }
    const uint8_t head[2] = {where, sender};
    Sha256 inner;
    inner.Add(in.data(), in.size());
    inner.Add(head, sizeof(head));
    inner.Add(data, n);
    const auto sum = inner.Sum();
    Sha256 outer;
    outer.Add(out.data(), out.size());
    outer.Add(sum.data(), sum.size());
    return outer.Sum();
}

inline void Seal(std::vector<uint8_t>& b, const PairKey& key, uint8_t where, uint32_t sender)
{
    const auto sum = SealOf(key, where, static_cast<uint8_t>(sender), b.data(), b.size());
    b.insert(b.end(), sum.begin(), sum.begin() + kSealLen);
}

// takes the seal off, false = not from them
inline bool Unseal(const uint8_t* p, size_t& n, const PairKey& key, uint8_t where, uint32_t sender)
{
    if (n < kSealLen || !HasKey(key)) {
        return false;
    }
    const size_t size = n - kSealLen;
    const auto sum = SealOf(key, where, static_cast<uint8_t>(sender), p, size);
    uint8_t diff = 0;
    for (size_t i = 0; i < kSealLen; ++i) {
        diff |= sum[i] ^ p[size + i];
    }
    if (diff) {
        return false;
    }
    n = size;
    return true;
}

inline std::string KeyText(const PairKey& key)
{
    std::string out;
    for (const uint8_t v : key) {
        out += "0123456789abcdef"[v >> 4];
        out += "0123456789abcdef"[v & 15];
    }
    return out;
}

inline PairKey KeyFrom(const std::string& text)
{
    PairKey key{};
    const std::string digits = "0123456789abcdef";
    if (text.size() != key.size() * 2 || text.find_first_not_of(digits) != std::string::npos) {
        return key;
    }
    for (size_t i = 0; i < key.size(); ++i) {
        key[i] = static_cast<uint8_t>(digits.find(text[i * 2]) << 4 | digits.find(text[i * 2 + 1]));
    }
    return key;
}
