#include "strtable.h"

#include <cstring>

namespace {
const size_t HEADER_AT = 130;
const size_t PAIRS_AT = 152;

uint32_t rd32(const std::vector<unsigned char>& d, size_t at) {
    return d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (uint32_t(d[at + 3]) << 24);
}
void wr16(std::vector<unsigned char>& d, uint32_t v) {
    d.push_back(v & 0xff);
    d.push_back((v >> 8) & 0xff);
}
void wr32(std::vector<unsigned char>& d, uint32_t v) {
    wr16(d, v & 0xffff);
    wr16(d, v >> 16);
}
bool cstr(const std::vector<unsigned char>& d, size_t at, std::string& out) {
    if (at >= d.size()) return false;
    const void* end = std::memchr(&d[at], 0, d.size() - at);
    if (!end) return false;
    out.assign(reinterpret_cast<const char*>(&d[at]), static_cast<const unsigned char*>(end) - &d[at]);
    return true;
}
}  // namespace

bool StrTable::parse(const std::vector<unsigned char>& d) {
    if (d.size() < PAIRS_AT) return false;
    head_.assign(d.begin(), d.begin() + HEADER_AT);
    version_ = uint16_t(d[HEADER_AT] | (d[HEADER_AT + 1] << 8));
    for (int i = 0; i < 5; ++i) fields_[i] = rd32(d, HEADER_AT + 2 + 4 * i);
    uint32_t count = fields_[4], vsize = fields_[3];
    size_t vbase = PAIRS_AT + 8ull * count;
    if (vbase + vsize + 12 > d.size()) return false;
    hashes_.clear();
    texts_.clear();
    keys_.clear();
    for (uint32_t k = 0; k < count; ++k) {
        uint32_t h = rd32(d, PAIRS_AT + 8 * k), o = rd32(d, PAIRS_AT + 8 * k + 4);
        std::string s;
        if (!cstr(d, vbase + o, s)) return false;
        hashes_.push_back(h);
        texts_[h] = s;
    }
    size_t kb = vbase + vsize;
    uint32_t kcount = rd32(d, kb + 8);
    size_t kbase = kb + 12 + 8ull * kcount;
    if (kbase > d.size()) return false;
    for (uint32_t k = 0; k < kcount; ++k) {
        uint32_t h = rd32(d, kb + 12 + 8 * k), o = rd32(d, kb + 16 + 8 * k);
        std::string s;
        if (!cstr(d, kbase + o, s)) return false;
        keys_.emplace_back(h, s);
    }
    return true;
}

bool StrTable::set_text(const std::string& key, const std::string& text) {
    for (auto& kv : keys_)
        if (kv.second == key) { texts_[kv.first] = text; return true; }
    return false;
}

const std::string* StrTable::text(const std::string& key) const {
    for (const auto& kv : keys_)
        if (kv.second == key) {
            auto t = texts_.find(kv.first);
            return t == texts_.end() ? nullptr : &t->second;
        }
    return nullptr;
}

std::vector<unsigned char> StrTable::build() const {
    std::vector<unsigned char> values, keys;
    std::vector<uint32_t> voffs, koffs;
    for (uint32_t h : hashes_) {
        voffs.push_back(uint32_t(values.size()));
        const std::string& s = texts_.at(h);
        values.insert(values.end(), s.begin(), s.end());
        values.push_back(0);
    }
    for (auto& kv : keys_) {
        koffs.push_back(uint32_t(keys.size()));
        keys.insert(keys.end(), kv.second.begin(), kv.second.end());
        keys.push_back(0);
    }
    uint32_t count = uint32_t(hashes_.size());
    uint32_t pv = 8 * count + uint32_t(values.size());
    std::vector<unsigned char> out(head_);
    wr16(out, version_);
    wr32(out, fields_[0]);
    wr32(out, uint32_t(PAIRS_AT) + pv);
    wr32(out, pv);
    wr32(out, uint32_t(values.size()));
    wr32(out, count);
    for (uint32_t k = 0; k < count; ++k) wr32(out, hashes_[k]), wr32(out, voffs[k]);
    out.insert(out.end(), values.begin(), values.end());
    wr32(out, uint32_t(8 * keys_.size() + keys.size()));
    wr32(out, uint32_t(keys.size()));
    wr32(out, uint32_t(keys_.size()));
    for (size_t k = 0; k < keys_.size(); ++k) wr32(out, keys_[k].first), wr32(out, koffs[k]);
    out.insert(out.end(), keys.begin(), keys.end());
    return out;
}
