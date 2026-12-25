// menu archives built at boot from the user's disc + patch/, written to our files/
// files/ is only mounted while netplay is on

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

void MenuLog(const char* fmt, ...);

namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

constexpr const char* kStamp = ".patched";

std::optional<Bytes> ReadFile(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return Bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool WriteFile(const fs::path& path, const Bytes& data)
{
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    const fs::path tmp = path.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()))) {
            return false;
        }
    }
    fs::rename(tmp, path, ec);
    return !ec;
}

uint64_t Fnv(const Bytes& b)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (uint8_t x : b) {
        h = (h ^ x) * 0x100000001b3ull;
    }
    return h;
}

uint32_t Be32(const Bytes& d, size_t at)
{
    return uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 | uint32_t(d[at + 2]) << 8 | d[at + 3];
}

void PutBe32(Bytes& d, size_t at, uint32_t v)
{
    d[at] = uint8_t(v >> 24);
    d[at + 1] = uint8_t(v >> 16);
    d[at + 2] = uint8_t(v >> 8);
    d[at + 3] = uint8_t(v);
}

std::optional<Bytes> Lz11Decode(const Bytes& d)
{
    if (d.size() < 4 || d[0] != 0x11) {
        return std::nullopt;
    }
    size_t size = d[1] | d[2] << 8 | d[3] << 16;
    size_t i = 4;
    if (size == 0) {
        if (d.size() < 8) {
            return std::nullopt;
        }
        size = d[4] | d[5] << 8 | d[6] << 16 | size_t(d[7]) << 24;
        i = 8;
    }
    Bytes out;
    out.reserve(size);
    while (out.size() < size) {
        if (i >= d.size()) {
            return std::nullopt;
        }
        const uint8_t flags = d[i++];
        for (int b = 0; b < 8 && out.size() < size; ++b) {
            if (!(flags & (0x80 >> b))) {
                if (i >= d.size()) {
                    return std::nullopt;
                }
                out.push_back(d[i++]);
                continue;
            }
            if (i + 1 >= d.size()) {
                return std::nullopt;
            }
            const uint8_t a = d[i];
            size_t n = 0;
            size_t disp = 0;
            if ((a >> 4) == 0) {
                if (i + 2 >= d.size()) {
                    return std::nullopt;
                }
                n = ((a & 15) << 4 | d[i + 1] >> 4) + 0x11;
                disp = ((d[i + 1] & 15) << 8 | d[i + 2]) + 1;
                i += 3;
            } else if ((a >> 4) == 1) {
                if (i + 3 >= d.size()) {
                    return std::nullopt;
                }
                n = ((a & 15) << 12 | d[i + 1] << 4 | d[i + 2] >> 4) + 0x111;
                disp = ((d[i + 2] & 15) << 8 | d[i + 3]) + 1;
                i += 4;
            } else {
                n = (a >> 4) + 1;
                disp = ((a & 15) << 8 | d[i + 1]) + 1;
                i += 2;
            }
            if (disp > out.size()) {
                return std::nullopt;
            }
            for (size_t k = 0; k < n; ++k) {
                out.push_back(out[out.size() - disp]);
            }
        }
    }
    return out;
}

// quitting a stage loads the title menu while the pause menu is still being freed.
// it has to stay about as small as nintendo's or it lands on the pause menu's textures
Bytes Lz11Encode(const Bytes& d)
{
    constexpr size_t kMin = 3;
    constexpr size_t kMax = 0xFFFF + 0x111;
    constexpr size_t kWindow = 4096;
    constexpr int kTries = 256;
    const size_t size = d.size();
    Bytes out;
    out.reserve(size / 4 + 16);
    if (size < (1u << 24)) {
        out = {0x11, uint8_t(size), uint8_t(size >> 8), uint8_t(size >> 16)};
    } else {
        out = {0x11, 0, 0, 0, uint8_t(size), uint8_t(size >> 8), uint8_t(size >> 16), uint8_t(size >> 24)};
    }
    std::vector<int32_t> head(1u << 15, -1);
    std::vector<int32_t> prev(kWindow, -1);
    size_t added = 0;
    auto add = [&](size_t to) {
        for (; added < to; ++added) {
            if (added + kMin <= size) {
                const uint32_t h = ((d[added] << 16 | d[added + 1] << 8 | d[added + 2]) * 0x9E3779B1u) >> 17;
                prev[added % kWindow] = head[h];
                head[h] = static_cast<int32_t>(added);
            }
        }
    };
    struct Match {
        size_t n = 0;
        size_t disp = 0;
    };
    auto find = [&](size_t at) {
        Match best;
        add(at);
        if (at + kMin > size) {
            return best;
        }
        const size_t most = std::min(size - at, kMax);
        const uint32_t h = ((d[at] << 16 | d[at + 1] << 8 | d[at + 2]) * 0x9E3779B1u) >> 17;
        int32_t c = head[h];
        for (int t = 0; t < kTries && c >= 0 && at - c <= kWindow; ++t) {
            const size_t disp = at - c;
            // 1 breaks the game's 16 bit unpacker
            if (disp > 1 && (best.n == 0 || d[c + best.n] == d[at + best.n])) {
                size_t n = 0;
                while (n < most && d[c + n] == d[at + n]) {
                    ++n;
                }
                if (n > best.n) {
                    best = {n, disp};
                    if (n == most) {
                        break;
                    }
                }
            }
            const int32_t next = prev[c % kWindow];
            if (next >= c) {
                break;
            }
            c = next;
        }
        if (best.n < kMin) {
            best = {};
        }
        return best;
    };
    size_t i = 0;
    Match m = find(0);
    while (i < size) {
        const size_t flags = out.size();
        out.push_back(0);
        for (int b = 0; b < 8 && i < size; ++b) {
            Match next;
            const bool peek = m.n != 0 && m.n < 64 && i + 1 < size;
            if (peek) {
                next = find(i + 1);
            }
            if (m.n == 0 || next.n > m.n) {
                out.push_back(d[i++]);
                m = peek ? next : find(i);
                continue;
            }
            out[flags] |= uint8_t(0x80 >> b);
            const size_t disp = m.disp - 1;
            if (m.n <= 0x10) {
                out.push_back(uint8_t((m.n - 1) << 4 | disp >> 8));
            } else if (m.n <= 0x110) {
                const size_t n = m.n - 0x11;
                out.push_back(uint8_t(n >> 4));
                out.push_back(uint8_t(n << 4 | disp >> 8));
            } else {
                const size_t n = m.n - 0x111;
                out.push_back(uint8_t(0x10 | n >> 12));
                out.push_back(uint8_t(n >> 4));
                out.push_back(uint8_t(n << 4 | disp >> 8));
            }
            out.push_back(uint8_t(disp));
            i += m.n;
            m = find(i);
        }
    }
    return out;
}

struct Node {
    std::string name;
    bool dir = false;
    Bytes data;
    std::vector<Node> kids;
};

bool U8Read(const Bytes& d, size_t first, size_t end, size_t strings, Node& parent)
{
    for (size_t k = first; k < end;) {
        const size_t at = 0x20 + k * 12;
        if (at + 12 > strings) {
            return false;
        }
        Node n;
        const size_t nameAt = strings + (Be32(d, at) & 0xFFFFFF);
        if (nameAt >= d.size()) {
            return false;
        }
        n.name = reinterpret_cast<const char*>(&d[nameAt]);
        const uint32_t a = Be32(d, at + 4);
        const uint32_t b = Be32(d, at + 8);
        if (d[at] == 1) {
            n.dir = true;
            if (b <= k || b > end || !U8Read(d, k + 1, b, strings, n)) {
                return false;
            }
            k = b;
        } else {
            if (size_t(a) + b > d.size()) {
                return false;
            }
            n.data.assign(d.begin() + a, d.begin() + a + b);
            ++k;
        }
        parent.kids.push_back(std::move(n));
    }
    return true;
}

std::optional<Node> U8Parse(const Bytes& d)
{
    if (d.size() < 0x2C || Be32(d, 0) != 0x55AA382D || Be32(d, 4) != 0x20) {
        return std::nullopt;
    }
    const size_t count = Be32(d, 0x28);
    const size_t strings = 0x20 + count * 12;
    if (count == 0 || strings > d.size()) {
        return std::nullopt;
    }
    Node root;
    root.dir = true;
    if (!U8Read(d, 1, count, strings, root)) {
        return std::nullopt;
    }
    return root;
}

void U8Count(const Node& n, size_t& nodes, size_t& names)
{
    for (const Node& k : n.kids) {
        ++nodes;
        names += k.name.size() + 1;
        if (k.dir) {
            U8Count(k, nodes, names);
        }
    }
}

struct U8Writer {
    Bytes& out;
    size_t strings;
    size_t nameAt = 1;
    size_t dataAt;
    size_t index = 1;

    void Write(const Node& dir, uint32_t parent)
    {
        for (const Node& k : dir.kids) {
            const size_t me = index++;
            const size_t at = 0x20 + me * 12;
            std::memcpy(&out[strings + nameAt], k.name.c_str(), k.name.size() + 1);
            PutBe32(out, at, uint32_t(nameAt));
            out[at] = k.dir ? 1 : 0;
            nameAt += k.name.size() + 1;
            if (k.dir) {
                PutBe32(out, at + 4, parent);
                Write(k, uint32_t(me));
                PutBe32(out, at + 8, uint32_t(index));
            } else {
                dataAt = (dataAt + 31) & ~size_t(31);
                if (out.size() < dataAt + k.data.size()) {
                    out.resize(dataAt + k.data.size());
                }
                std::memcpy(&out[dataAt], k.data.data(), k.data.size());
                PutBe32(out, at + 4, uint32_t(dataAt));
                PutBe32(out, at + 8, uint32_t(k.data.size()));
                dataAt += k.data.size();
            }
        }
    }
};

Bytes U8Build(const Node& root)
{
    size_t nodes = 1;
    size_t names = 1;
    U8Count(root, nodes, names);
    const size_t strings = 0x20 + nodes * 12;
    const size_t header = nodes * 12 + names;
    const size_t data = (0x20 + header + 31) & ~size_t(31);
    Bytes out(data, 0);
    PutBe32(out, 0, 0x55AA382D);
    PutBe32(out, 4, 0x20);
    PutBe32(out, 8, uint32_t(header));
    PutBe32(out, 12, uint32_t(data));
    out[0x20] = 1;
    PutBe32(out, 0x28, uint32_t(nodes));
    U8Writer w{out, strings, 1, data};
    w.Write(root, 0);
    out.resize((out.size() + 31) & ~size_t(31));
    return out;
}

const Node* Find(const Node& root, const std::string& path)
{
    const Node* at = &root;
    std::stringstream parts(path);
    std::string part;
    while (std::getline(parts, part, '/')) {
        const Node* next = nullptr;
        for (const Node& k : at->kids) {
            if (k.name == part) {
                next = &k;
                break;
            }
        }
        if (!next) {
            return nullptr;
        }
        at = next;
    }
    return at->dir ? nullptr : at;
}

bool Put(Node& root, const std::string& path, Bytes data)
{
    Node* at = &root;
    std::stringstream parts(path);
    std::string part;
    std::vector<std::string> list;
    while (std::getline(parts, part, '/')) {
        list.push_back(part);
    }
    for (size_t i = 0; i + 1 < list.size(); ++i) {
        Node* next = nullptr;
        for (Node& k : at->kids) {
            if (k.dir && k.name == list[i]) {
                next = &k;
                break;
            }
        }
        if (!next) {
            Node d;
            d.name = list[i];
            d.dir = true;
            at->kids.push_back(std::move(d));
            next = &at->kids.back();
        }
        at = next;
    }
    for (Node& k : at->kids) {
        if (!k.dir && k.name == list.back()) {
            k.data = std::move(data);
            return true;
        }
    }
    Node f;
    f.name = list.back();
    f.data = std::move(data);
    at->kids.push_back(std::move(f));
    return true;
}

size_t Varint(const Bytes& d, size_t& i)
{
    size_t v = 0;
    for (int shift = 0; i < d.size() && shift < 63; shift += 7) {
        const uint8_t b = d[i++];
        v |= size_t(b & 0x7f) << shift;
        if (!(b & 0x80)) {
            return v;
        }
    }
    return SIZE_MAX;
}

std::optional<Bytes> ApplyDelta(const Bytes& base, const Bytes& delta)
{
    Bytes out;
    for (size_t i = 0; i < delta.size();) {
        const uint8_t op = delta[i++];
        if (op == 0) {
            const size_t off = Varint(delta, i);
            const size_t len = Varint(delta, i);
            if (off > base.size() || len > base.size() - off) {
                return std::nullopt;
            }
            out.insert(out.end(), base.begin() + off, base.begin() + off + len);
        } else if (op == 1) {
            const size_t len = Varint(delta, i);
            if (len > delta.size() - i) {
                return std::nullopt;
            }
            out.insert(out.end(), delta.begin() + i, delta.begin() + i + len);
            i += len;
        } else {
            return std::nullopt;
        }
    }
    return out;
}

// outlined ia4 font off the disc -> small i4 one, ink only, first sheets
std::optional<Bytes> SmallFont(const Bytes& d, size_t keep)
{
    auto be16 = [&](size_t at) { return size_t(d[at] << 8 | d[at + 1]); };
    constexpr size_t t = 48;
    constexpr size_t kImage = 96;
    if (d.size() < kImage || std::memcmp(&d[0], "RFNT", 4) != 0 || std::memcmp(&d[t], "TGLP", 4) != 0) {
        return std::nullopt;
    }
    const size_t size = Be32(d, t + 4);
    const size_t sheet = Be32(d, t + 12);
    const size_t w = be16(t + 24);
    const size_t h = be16(t + 26);
    const size_t end = t + size;
    if (be16(t + 18) != 2 || be16(t + 16) < keep || Be32(d, t + 28) != kImage || sheet != w * h || w % 8 || h % 8 ||
        end > d.size() || kImage + keep * sheet > end) {
        return std::nullopt;
    }
    Bytes out(d.begin(), d.begin() + kImage);
    for (size_t s = 0; s < keep; ++s) {
        // ia4 blocks are 8x4, i4 blocks 8x8
        const uint8_t* base = &d[kImage + s * sheet];
        for (size_t by = 0; by < h; by += 8) {
            for (size_t bx = 0; bx < w; bx += 8) {
                for (size_t y = 0; y < 8; ++y) {
                    const uint8_t* row = base + ((by + y) / 4 * (w / 8) + bx / 8) * 32 + y % 4 * 8;
                    auto ink = [&](size_t x) { return ((row[x] >> 4) * (row[x] & 15) + 7) / 15; };
                    for (size_t x = 0; x < 8; x += 2) {
                        out.push_back(uint8_t(ink(x) << 4 | ink(x + 1)));
                    }
                }
            }
        }
    }
    const size_t tail = out.size();
    const size_t cut = end - tail;
    out.insert(out.end(), d.begin() + end, d.end());
    auto shift = [&](size_t at) {
        if (const size_t v = Be32(out, at); v > end) {
            PutBe32(out, at, uint32_t(v - cut));
        }
    };
    PutBe32(out, 8, uint32_t(out.size()));
    PutBe32(out, t + 4, uint32_t(size - cut));
    PutBe32(out, t + 12, uint32_t(sheet / 2));
    PutBe32(out, t + 16, uint32_t(keep << 16));
    shift(36);
    shift(40);
    // width and char map chains
    for (size_t p = tail; p + 20 <= out.size();) {
        if (std::memcmp(&out[p], "CWDH", 4) == 0) {
            shift(p + 12);
        } else if (std::memcmp(&out[p], "CMAP", 4) == 0) {
            shift(p + 16);
        }
        const size_t step = Be32(out, p + 4);
        if (step < 8) {
            return std::nullopt;
        }
        p += step;
    }
    return out;
}

std::string Unquote(std::string v)
{
    const size_t a = v.find('"');
    const size_t b = v.rfind('"');
    return a != std::string::npos && b > a ? v.substr(a + 1, b - a - 1) : std::string();
}

// UserData/Config.toml [paths] dvd_root, relative to UserData
std::optional<fs::path> DiscFiles(const fs::path& modRoot)
{
    const fs::path userData = modRoot.parent_path().parent_path();
    std::ifstream in(userData / "Config.toml");
    std::string line;
    std::string section;
    while (std::getline(in, line)) {
        const size_t s = line.find_first_not_of(" \t");
        if (s == std::string::npos || line[s] == '#') {
            continue;
        }
        if (line[s] == '[') {
            section = line.substr(s, line.find(']') - s + 1);
            continue;
        }
        if (section == "[paths]" && line.compare(s, 8, "dvd_root") == 0) {
            fs::path dvd = fs::u8path(Unquote(line.substr(line.find('=') + 1)));
            if (dvd.empty()) {
                return std::nullopt;
            }
            if (dvd.is_relative()) {
                dvd = userData / dvd;
            }
            return (dvd / "files").lexically_normal();
        }
    }
    return std::nullopt;
}

struct Op {
    std::string kind;
    std::string member;
    std::string a;
    std::string b;
    std::string hash;
};

struct Job {
    std::string archive;
    std::vector<Op> ops;
    // whole loose file, ops[0] = delta blob
    bool file = false;
};

std::string StampOf(const Bytes& manifest, const fs::path& disc, const std::vector<Job>& jobs)
{
    // packed = rebuilt once for everyone who has the old 10 MB ones
    std::string s = "packed\n" + std::to_string(Fnv(manifest)) + "\n" + disc.u8string() + "\n";
    std::error_code ec;
    for (const Job& j : jobs) {
        const fs::path p = disc / fs::u8path(j.archive);
        s += j.archive + " " + std::to_string(fs::file_size(p, ec)) + " " +
             std::to_string(static_cast<long long>(fs::last_write_time(p, ec).time_since_epoch().count())) + "\n";
    }
    return s;
}

} // namespace

void PatchFiles(const char* root)
{
    const fs::path mod = fs::u8path(root);
    const auto manifest = ReadFile(mod / "patch" / "patch.txt");
    if (!manifest) {
        return;
    }
    const auto disc = DiscFiles(mod);
    if (!disc) {
        MenuLog("no dvd_root in Config.toml, online menu missing");
        return;
    }
    std::vector<Job> jobs;
    std::istringstream text(std::string(manifest->begin(), manifest->end()));
    std::string line;
    while (std::getline(text, line)) {
        std::istringstream w(line);
        Op op;
        w >> op.kind;
        if (op.kind == "archive") {
            jobs.push_back({});
            w >> jobs.back().archive;
            continue;
        }
        // file <path> <blob> <hash>
        if (op.kind == "file") {
            jobs.push_back({});
            jobs.back().file = true;
            w >> jobs.back().archive >> op.a >> op.hash;
            jobs.back().ops.push_back(op);
            continue;
        }
        if (jobs.empty() || op.kind.empty()) {
            continue;
        }
        // copy <member> <archive> <member> / delta <member> <base member> <blob> / raw <member> <blob> /
        // font <member> <loose file> <sheets>, then hash
        w >> op.member >> op.a;
        if (op.kind != "raw") {
            w >> op.b;
        }
        w >> op.hash;
        jobs.back().ops.push_back(op);
    }

    const fs::path out = mod / "files";
    const std::string stamp = StampOf(*manifest, *disc, jobs);
    if (const auto old = ReadFile(mod / kStamp); old && std::string(old->begin(), old->end()) == stamp) {
        bool all = true;
        for (const Job& j : jobs) {
            all = all && fs::is_regular_file(out / fs::u8path(j.archive));
        }
        if (all) {
            return;
        }
    }

    std::map<std::string, std::optional<Node>> cache;
    auto load = [&](const std::string& rel) -> const Node* {
        auto it = cache.find(rel);
        if (it == cache.end()) {
            std::optional<Node> n;
            if (const auto raw = ReadFile(*disc / fs::u8path(rel))) {
                if (const auto plain = Lz11Decode(*raw)) {
                    n = U8Parse(*plain);
                }
            }
            it = cache.emplace(rel, std::move(n)).first;
        }
        return it->second ? &*it->second : nullptr;
    };

    int done = 0;
    for (const Job& j : jobs) {
        const fs::path target = out / fs::u8path(j.archive);
        std::error_code ec;
        fs::remove(target, ec);
        if (j.file) {
            const auto raw = ReadFile(*disc / fs::u8path(j.archive));
            const auto blob = ReadFile(mod / "patch" / j.ops[0].a);
            std::optional<Bytes> data;
            if (raw && blob) {
                data = ApplyDelta(*raw, *blob);
            }
            char want[17];
            std::snprintf(want, sizeof(want), "%016llx", data ? static_cast<unsigned long long>(Fnv(*data)) : 0ull);
            if (!data || j.ops[0].hash != want) {
                MenuLog("patch: %s doesn't match this disc", j.archive.c_str());
                continue;
            }
            if (WriteFile(target, *data)) {
                ++done;
            }
            continue;
        }
        const Node* base = load(j.archive);
        if (!base) {
            MenuLog("patch: can't read %s from the disc", j.archive.c_str());
            continue;
        }
        Node arc = *base;
        bool ok = true;
        for (const Op& op : j.ops) {
            std::optional<Bytes> data;
            if (op.kind == "copy") {
                const Node* src = load(op.a);
                const Node* m = src ? Find(*src, op.b) : nullptr;
                if (m) {
                    data = m->data;
                }
            } else if (op.kind == "delta") {
                const Node* m = Find(*base, op.a);
                const auto blob = ReadFile(mod / "patch" / op.b);
                if (m && blob) {
                    data = ApplyDelta(m->data, *blob);
                }
            } else if (op.kind == "font") {
                if (const auto raw = ReadFile(*disc / fs::u8path(op.a))) {
                    data = SmallFont(*raw, size_t(std::atoi(op.b.c_str())));
                }
            } else if (op.kind == "raw") {
                data = ReadFile(mod / "patch" / op.a);
            }
            char want[17];
            std::snprintf(want, sizeof(want), "%016llx", data ? static_cast<unsigned long long>(Fnv(*data)) : 0ull);
            if (!data || op.hash != want) {
                MenuLog("patch: %s %s doesn't match this disc", j.archive.c_str(), op.member.c_str());
                ok = false;
                break;
            }
            Put(arc, op.member, std::move(*data));
        }
        if (ok && WriteFile(target, Lz11Encode(U8Build(arc)))) {
            ++done;
        }
    }
    if (done == static_cast<int>(jobs.size())) {
        WriteFile(mod / kStamp, Bytes(stamp.begin(), stamp.end()));
    }
    MenuLog("patched %d of %zu menu archives", done, jobs.size());
}
