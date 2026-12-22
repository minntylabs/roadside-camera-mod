#include "zipread.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace {

// ---------- DEFLATE decoder (canonical Huffman, as in RFC 1951) ----------

struct Bits {
    const std::vector<unsigned char>& in;
    size_t pos = 0;
    uint32_t buf = 0;
    int cnt = 0;
    bool bad = false;
    explicit Bits(const std::vector<unsigned char>& v) : in(v) {}
    int get(int need) {
        uint32_t val = buf;
        while (cnt < need) {
            if (pos >= in.size()) { bad = true; return 0; }
            val |= uint32_t(in[pos++]) << cnt;
            cnt += 8;
        }
        buf = val >> need;
        cnt -= need;
        return int(val & ((1u << need) - 1));
    }
};

struct Huffman {
    short count[16] = {};
    short symbol[320] = {};
    // Build from code lengths; returns false if over-subscribed.
    bool build(const short* length, int n) {
        std::memset(count, 0, sizeof count);
        for (int s = 0; s < n; ++s) count[length[s]]++;
        if (count[0] == n) return true;  // no codes: fine (only if unused)
        int left = 1;
        for (int len = 1; len < 16; ++len) {
            left <<= 1;
            left -= count[len];
            if (left < 0) return false;
        }
        short offs[16];
        offs[1] = 0;
        for (int len = 1; len < 15; ++len) offs[len + 1] = offs[len] + count[len];
        for (int s = 0; s < n; ++s)
            if (length[s]) symbol[offs[length[s]]++] = short(s);
        return true;
    }
    int decode(Bits& b) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16; ++len) {
            code |= b.get(1);
            if (b.bad) return -1;
            int c = count[len];
            if (code - c < first) return symbol[index + (code - first)];
            index += c;
            first += c;
            first <<= 1;
            code <<= 1;
        }
        return -1;
    }
};

const short LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                         35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const short LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const short DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
                         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
                         6145, 8193, 12289, 16385, 24577};
const short DEXT[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(Bits& b, std::vector<unsigned char>& out, const Huffman& lit, const Huffman& dist) {
    for (;;) {
        int sym = lit.decode(b);
        if (sym < 0) return false;
        if (sym < 256) { out.push_back((unsigned char)sym); continue; }
        if (sym == 256) return true;
        sym -= 257;
        if (sym >= 29) return false;
        int len = LBASE[sym] + b.get(LEXT[sym]);
        int ds = dist.decode(b);
        if (ds < 0 || ds >= 30) return false;
        size_t d = size_t(DBASE[ds] + b.get(DEXT[ds]));
        if (b.bad || d > out.size()) return false;
        size_t from = out.size() - d;
        for (int i = 0; i < len; ++i) out.push_back(out[from + i]);
    }
}

bool fixed_block(Bits& b, std::vector<unsigned char>& out) {
    static Huffman lit, dist;
    static bool ready = false;
    if (!ready) {
        short l[288];
        int s = 0;
        for (; s < 144; ++s) l[s] = 8;
        for (; s < 256; ++s) l[s] = 9;
        for (; s < 280; ++s) l[s] = 7;
        for (; s < 288; ++s) l[s] = 8;
        lit.build(l, 288);
        for (s = 0; s < 30; ++s) l[s] = 5;
        dist.build(l, 30);
        ready = true;
    }
    return codes(b, out, lit, dist);
}

bool dynamic_block(Bits& b, std::vector<unsigned char>& out) {
    static const short ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    int nlen = b.get(5) + 257, ndist = b.get(5) + 1, ncode = b.get(4) + 4;
    if (b.bad || nlen > 286 || ndist > 30) return false;
    short lengths[320] = {};
    for (int i = 0; i < ncode; ++i) lengths[ORDER[i]] = short(b.get(3));
    Huffman lencode;
    if (!lencode.build(lengths, 19)) return false;
    int index = 0;
    while (index < nlen + ndist) {
        int sym = lencode.decode(b);
        if (sym < 0) return false;
        if (sym < 16) { lengths[index++] = short(sym); continue; }
        short len = 0;
        int rep;
        if (sym == 16) {
            if (index == 0) return false;
            len = lengths[index - 1];
            rep = 3 + b.get(2);
        } else if (sym == 17) {
            rep = 3 + b.get(3);
        } else {
            rep = 11 + b.get(7);
        }
        if (index + rep > nlen + ndist) return false;
        while (rep--) lengths[index++] = len;
    }
    Huffman lit, dist;
    if (!lit.build(lengths, nlen) || !dist.build(lengths + nlen, ndist)) return false;
    return codes(b, out, lit, dist);
}

bool stored_block(Bits& b, std::vector<unsigned char>& out) {
    b.buf = 0;
    b.cnt = 0;  // skip to byte boundary
    if (b.pos + 4 > b.in.size()) return false;
    unsigned len = b.in[b.pos] | (b.in[b.pos + 1] << 8);
    b.pos += 4;
    if (b.pos + len > b.in.size()) return false;
    out.insert(out.end(), b.in.begin() + b.pos, b.in.begin() + b.pos + len);
    b.pos += len;
    return true;
}

// ---------- zip container ----------

uint32_t u16(const unsigned char* p) { return p[0] | (p[1] << 8); }
uint32_t u32(const unsigned char* p) { return u16(p) | (u16(p + 2) << 16); }

bool read_file(const std::string& path, std::vector<unsigned char>& data) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    data.resize(n > 0 ? size_t(n) : 0);
    bool ok = n >= 0 && std::fread(data.data(), 1, data.size(), f) == data.size();
    std::fclose(f);
    return ok;
}

}  // namespace

bool inflate_raw(const std::vector<unsigned char>& in, std::vector<unsigned char>& out) {
    Bits b(in);
    int last;
    do {
        last = b.get(1);
        int type = b.get(2);
        if (b.bad) return false;
        bool ok = type == 0 ? stored_block(b, out)
                : type == 1 ? fixed_block(b, out)
                : type == 2 ? dynamic_block(b, out)
                : false;
        if (!ok || b.bad) return false;
    } while (!last);
    return true;
}

bool zip_extract(const std::string& zip_path, const std::string& name,
                 std::vector<unsigned char>& out, std::string& err) {
    std::vector<unsigned char> z;
    if (!read_file(zip_path, z)) { err = "cannot read " + zip_path; return false; }
    // End of central directory: last 22+ bytes, signature 0x06054b50.
    if (z.size() < 22) { err = "not a zip: " + zip_path; return false; }
    size_t eocd = z.size() - 22;
    while (eocd > 0 && u32(&z[eocd]) != 0x06054b50) --eocd;
    if (u32(&z[eocd]) != 0x06054b50) { err = "not a zip: " + zip_path; return false; }
    size_t n = u16(&z[eocd + 10]), p = u32(&z[eocd + 16]);
    for (size_t i = 0; i < n; ++i) {
        if (p + 46 > z.size() || u32(&z[p]) != 0x02014b50) break;
        uint32_t method = u16(&z[p + 10]), csize = u32(&z[p + 20]), usize = u32(&z[p + 24]);
        uint32_t nlen = u16(&z[p + 28]), xlen = u16(&z[p + 30]), clen = u16(&z[p + 32]);
        uint32_t local = u32(&z[p + 42]);
        std::string entry(reinterpret_cast<const char*>(&z[p + 46]), nlen);
        p += 46 + nlen + xlen + clen;
        if (strcasecmp(entry.c_str(), name.c_str()) != 0) continue;
        if (local + 30 > z.size()) break;
        size_t data = local + 30 + u16(&z[local + 26]) + u16(&z[local + 28]);
        if (data + csize > z.size()) break;
        std::vector<unsigned char> comp(z.begin() + data, z.begin() + data + csize);
        out.clear();
        if (method == 0) out = comp;
        else if (method != 8 || !inflate_raw(comp, out)) {
            err = "cannot unpack " + name;
            return false;
        }
        if (out.size() != usize) { err = "size mismatch unpacking " + name; return false; }
        return true;
    }
    err = name + " not found in " + zip_path;
    return false;
}
