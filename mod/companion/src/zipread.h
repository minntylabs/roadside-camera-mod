// Read one file out of a .zip archive (stored or deflate), no zlib needed.
// Used by the installer to read the game's own UI string tables so the mod
// never ships game data.
#pragma once
#include <string>
#include <vector>

// Raw DEFLATE (RFC 1951) decoder. Returns false on corrupt data.
bool inflate_raw(const std::vector<unsigned char>& in, std::vector<unsigned char>& out);

// Extract `name` (exact, case-insensitive) from the zip at `zip_path`.
// On failure returns false and sets `err`.
bool zip_extract(const std::string& zip_path, const std::string& name,
                 std::vector<unsigned char>& out, std::string& err);
