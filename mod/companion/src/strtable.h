// Forza Horizon 6 UI string table (.str) - parse, change texts, rebuild.
// Port of tools/mod/strtable.py (see there for the file layout).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

class StrTable {
public:
    bool parse(const std::vector<unsigned char>& data);
    // Set the display text of key `key` (e.g. "IDS_CameraGroupCarRelative8").
    bool set_text(const std::string& key, const std::string& text);
    // Display text of key `key`, or nullptr if the table has none.
    const std::string* text(const std::string& key) const;
    std::vector<unsigned char> build() const;

private:
    std::vector<unsigned char> head_;                    // bytes before the header fields
    uint16_t version_ = 0;
    uint32_t fields_[5] = {};                            // 140, values_end, pv size, v size, count
    std::vector<uint32_t> hashes_;                       // in table order
    std::map<uint32_t, std::string> texts_;              // hash -> display text
    std::vector<std::pair<uint32_t, std::string>> keys_; // (hash, key) in key order
};
