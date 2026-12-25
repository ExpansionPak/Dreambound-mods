// mod checksums, packing and unpacking for online rooms

#include "mods.h"
#include "wc_mod_api.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

void MenuLog(const char* fmt, ...);
extern const WcModApi* g_api;

namespace fs = std::filesystem;

namespace {

constexpr size_t kListMax = 1000;
constexpr uint64_t kModMax = 64ull << 20;
constexpr size_t kFilesMax = 8192;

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

    std::string Hex()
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
        std::string out;
        for (const uint32_t v : h_) {
            for (int s = 28; s >= 0; s -= 4) {
                out += "0123456789abcdef"[(v >> s) & 15];
            }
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

struct Installed {
    ModRef ref;
    std::string digest;
    std::string root;
    bool on = false;
};
std::string g_root;

bool GoodId(const std::string& id)
{
    if (id.empty() || id.size() > 48 || id[0] == '.' || id.back() == '.') {
        return false;
    }
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    });
}

// plain relative path that means the same on every system
bool GoodPath(const std::string& path)
{
    if (path.empty() || path.size() > 200) {
        return false;
    }
    for (size_t at = 0; at <= path.size();) {
        const size_t end = std::min(path.find('/', at), path.size());
        const std::string part = path.substr(at, end - at);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ') {
            return false;
        }
        for (const char c : part) {
            if (c < 0x20 || c >= 0x7F || std::strchr("\\:*?\"<>|", c)) {
                return false;
            }
        }
        std::string stem = part.substr(0, part.find('.'));
        std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return char(std::toupper(c)); });
        if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL"
            || (stem.size() == 4 && (stem.rfind("COM", 0) == 0 || stem.rfind("LPT", 0) == 0))) {
            return false;
        }
        at = end + 1;
    }
    return true;
}

// settings a player owns, listed in mod.toml
std::set<std::string> KeepFiles(const fs::path& root)
{
    std::set<std::string> out{".source.toml"};
    std::ifstream f(root / "mod.toml");
    for (std::string line; std::getline(f, line);) {
        if (line.rfind("keep", 0) != 0 || line.find('=') == std::string::npos) {
            continue;
        }
        for (size_t at = line.find('"'); at != std::string::npos;) {
            const size_t end = line.find('"', at + 1);
            if (end == std::string::npos) {
                break;
            }
            out.insert(line.substr(at + 1, end - at - 1));
            at = line.find('"', end + 1);
        }
    }
    return out;
}

// sorted by path, false = too much or not ours to read
bool ListFiles(const fs::path& root, std::map<std::string, uint64_t>& out)
{
    const auto keep = KeepFiles(root);
    std::error_code ec;
    uint64_t total = 0;
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_symlink(ec)) {
            return false;
        }
        if (!it->is_regular_file(ec)) {
            continue;
        }
        const std::string path = it->path().lexically_relative(root).generic_u8string();
        if (keep.count(path)) {
            continue;
        }
        const uint64_t size = it->file_size(ec);
        total += size;
        out[path] = size;
        if (total > kModMax || out.size() > kFilesMax) {
            return false;
        }
    }
    return !ec && !out.empty();
}

// sha256 over path, 0, size as 8 bytes, data of every file, package.sh does the same
std::string Digest(const fs::path& root)
{
    std::map<std::string, uint64_t> files;
    if (!ListFiles(root, files)) {
        return "";
    }
    Sha256 sha;
    std::vector<char> buf(1 << 16);
    for (const auto& [path, size] : files) {
        sha.Add(path.c_str(), path.size() + 1);
        uint8_t n[8];
        for (int i = 0; i < 8; ++i) {
            n[i] = static_cast<uint8_t>(size >> (i * 8));
        }
        sha.Add(n, 8);
        std::ifstream f(root / fs::u8path(path), std::ios::binary);
        uint64_t got = 0;
        while (f.read(buf.data(), static_cast<std::streamsize>(buf.size())), f.gcount() > 0) {
            sha.Add(buf.data(), static_cast<size_t>(f.gcount()));
            got += static_cast<uint64_t>(f.gcount());
        }
        if (got != size) {
            return "";
        }
    }
    return sha.Hex();
}

// "id version sha256" lines, ours from package.sh, approved ones from the launcher
bool TrustedDigest(const std::string& id, const std::string& digest, size_t digits)
{
    static const auto list = [] {
        std::vector<std::pair<std::string, std::string>> out;
        const fs::path root = fs::u8path(g_root);
        for (const fs::path& file : {root / "trusted.txt", root / ".." / ".trusted.txt"}) {
            std::ifstream f(file);
            for (std::string name, version, sha; f >> name >> version >> sha;) {
                if (sha.size() == 64) {
                    out.emplace_back(name, sha);
                }
            }
        }
        return out;
    }();
    return digest.size() >= digits && std::any_of(list.begin(), list.end(), [&](const auto& t) {
        return t.first == id && t.second.compare(0, digits, digest, 0, digits) == 0;
    });
}

const std::vector<Installed>& All()
{
    static const std::vector<Installed> mods = [] {
        std::vector<Installed> out;
        WcModEntry e{};
        for (uint32_t i = 0; g_api->mod_get(i, &e); ++i) {
            if (std::strcmp(e.id, "netplay") == 0) {
                continue;
            }
            Installed m;
            m.root = e.root;
            m.on = (e.flags & WC_MOD_ON) != 0;
            m.digest = GoodId(e.id) ? Digest(fs::u8path(m.root)) : "";
            m.ref = {e.id, e.version, m.digest.substr(0, kHashLen), (e.flags & WC_MOD_CODE) != 0};
            for (char& c : m.ref.version) {
                c = std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '+' ? c : '_';
            }
            m.ref.version = m.ref.version.substr(0, 24);
            if (m.digest.empty()) {
                MenuLog("%s can't be used online, too big or odd files", e.id);
            }
            out.push_back(m);
        }
        return out;
    }();
    return mods;
}

} // namespace

std::vector<ModRef> ParseMods(const std::string& text)
{
    std::vector<ModRef> out;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string one = text.substr(at, end - at);
        at = end + 1;
        const size_t a = one.find('@');
        const size_t h = one.rfind('#');
        if (a == std::string::npos || h == std::string::npos || h < a) {
            continue;
        }
        ModRef m{one.substr(0, a), one.substr(a + 1, h - a - 1), one.substr(h + 1, kHashLen), false};
        m.code = one.size() == h + kHashLen + 2 && one.back() == 'c';
        const bool hex = m.hash.size() == kHashLen && m.hash.find_first_not_of("0123456789abcdef") == std::string::npos;
        const bool plain = std::all_of(m.version.begin(), m.version.end(), [](char c) { return c >= 0x20 && c < 0x7F; });
        if (GoodId(m.id) && m.id != "netplay" && hex && plain && m.version.size() <= 24
            && std::none_of(out.begin(), out.end(), [&](const ModRef& o) { return o.id == m.id; })) {
            out.push_back(m);
        }
    }
    return out;
}

std::string ModText(const std::vector<ModRef>& mods)
{
    std::string out;
    for (const ModRef& m : mods) {
        const std::string one = m.id + "@" + m.version + "#" + m.hash + (m.code ? "c" : "");
        if (out.size() + one.size() + 1 <= kListMax) {
            out += (out.empty() ? "" : ",") + one;
        }
    }
    return out;
}

void ModsInit(const std::string& root)
{
    g_root = root;
}

std::vector<ModRef> RunningMods(bool untrusted)
{
    std::vector<ModRef> out;
    for (const Installed& m : All()) {
        const bool trusted = TrustedDigest(m.ref.id, m.digest, 64);
        // these stay with whoever has them
        if (!m.on || m.digest.empty() || (trusted && (m.ref.id == "rich-presence" || m.ref.id == "stage-warp"))) {
            continue;
        }
        if (untrusted || trusted) {
            out.push_back(m.ref);
        }
    }
    return out;
}

std::vector<std::string> HelperMods()
{
    std::vector<std::string> out;
    for (const Installed& m : All()) {
        if (m.on && (m.ref.id == "dreamkit" || m.ref.id == "rich-presence" || m.ref.id == "stage-warp")
            && TrustedDigest(m.ref.id, m.digest, 64)) {
            out.push_back(m.ref.id);
        }
    }
    return out;
}

bool HaveMod(const ModRef& mod)
{
    return std::any_of(All().begin(), All().end(), [&](const Installed& m) {
        return m.ref.id == mod.id && !m.digest.empty() && m.ref.hash == mod.hash;
    });
}

bool RunsMod(const ModRef& mod)
{
    return std::any_of(All().begin(), All().end(), [&](const Installed& m) {
        return m.on && m.ref.id == mod.id && !m.digest.empty() && m.ref.hash == mod.hash;
    });
}

bool TrustedMod(const ModRef& mod)
{
    return TrustedDigest(mod.id, mod.hash, kHashLen);
}

namespace {

void PutNumber(std::vector<uint8_t>& b, uint32_t v)
{
    for (int i = 0; i < 4; ++i) {
        b.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
}

bool TakeNumber(const std::vector<uint8_t>& b, size_t& at, uint32_t& v)
{
    if (b.size() - at < 4) {
        return false;
    }
    v = b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (static_cast<uint32_t>(b[at + 3]) << 24);
    at += 4;
    return true;
}

// textures, sounds and text, disc files can be anything that isn't a program
bool PlainFile(const std::string& path)
{
    std::string ext = path.substr(std::min(path.rfind('.'), path.size()));
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    static const std::set<std::string> kPlain = {"", ".png", ".dds", ".toml", ".txt", ".md", ".json", ".ini", ".wav", ".ogg", ".brstm", ".keep"};
    static const std::set<std::string> kPrograms = {".so", ".dll", ".dylib", ".exe", ".com", ".scr", ".msi", ".bat", ".cmd", ".ps1", ".vbs",
                                                    ".js", ".lnk", ".url", ".sh", ".py", ".desktop", ".appimage", ".jar", ".reg", ".hta"};
    return path.rfind("files/", 0) == 0 ? !kPrograms.count(ext) : kPlain.count(ext) != 0;
}

} // namespace

std::vector<uint8_t> PackMod(const ModRef& mod)
{
    for (const Installed& m : All()) {
        if (m.ref.id != mod.id || m.ref.hash != mod.hash) {
            continue;
        }
        std::map<std::string, uint64_t> files;
        if (!ListFiles(fs::u8path(m.root), files)) {
            return {};
        }
        std::vector<uint8_t> out;
        for (const auto& [path, size] : files) {
            if (!GoodPath(path)) {
                MenuLog("%s can't be sent, file name %s", mod.id.c_str(), path.c_str());
                return {};
            }
            std::ifstream f(fs::u8path(m.root) / fs::u8path(path), std::ios::binary);
            const std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            PutNumber(out, static_cast<uint32_t>(path.size()));
            out.insert(out.end(), path.begin(), path.end());
            PutNumber(out, static_cast<uint32_t>(data.size()));
            out.insert(out.end(), data.begin(), data.end());
        }
        return out;
    }
    return {};
}

bool UnpackMod(const std::vector<uint8_t>& blob, const ModRef& mod, const std::string& folder)
{
    const fs::path root = fs::u8path(folder) / mod.id;
    std::error_code ec;
    fs::remove_all(root, ec);
    const auto fail = [&](const char* why) {
        MenuLog("%s refused, %s", mod.id.c_str(), why);
        fs::remove_all(root, ec);
        return false;
    };
    size_t files = 0;
    for (size_t at = 0; at < blob.size();) {
        uint32_t n = 0;
        if (!TakeNumber(blob, at, n) || n > blob.size() - at || ++files > kFilesMax) {
            return fail("damaged");
        }
        const std::string path(blob.begin() + static_cast<std::ptrdiff_t>(at), blob.begin() + static_cast<std::ptrdiff_t>(at + n));
        at += n;
        if (!GoodPath(path)) {
            return fail("bad file name");
        }
        // says it has no code, so it gets none
        if (!mod.code && !PlainFile(path)) {
            return fail("file type not allowed without code");
        }
        if (!TakeNumber(blob, at, n) || n > blob.size() - at) {
            return fail("damaged");
        }
        const fs::path to = root / fs::u8path(path);
        fs::create_directories(to.parent_path(), ec);
        std::ofstream f(to, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(blob.data() + at), static_cast<std::streamsize>(n));
        if (!f) {
            return fail("can't write it");
        }
        at += n;
    }
    // what arrived, not what the host says
    const std::string digest = Digest(root);
    if (digest.empty() || digest.compare(0, kHashLen, mod.hash) != 0) {
        return fail("checksum doesn't match");
    }
    if (TrustedMod(mod) && !TrustedDigest(mod.id, digest, 64)) {
        return fail("not the released files");
    }
    return true;
}
