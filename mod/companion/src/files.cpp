#include "files.h"

#include <windows.h>

#include <cstdio>

bool file_exists(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool make_dirs(const std::string& path) {
    for (size_t i = 3; i <= path.size(); ++i)
        if (i == path.size() || path[i] == '\\') CreateDirectoryA(path.substr(0, i).c_str(), nullptr);
    DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool read_file(const std::string& path, std::vector<unsigned char>& data) {
    data.clear();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.insert(data.end(), buf, buf + n);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

bool write_file(const std::string& path, const std::vector<unsigned char>& data) {
    const std::string tmp = path + ".roadside-tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = std::fclose(f) == 0 && ok;
    if (ok && move_file(tmp, path)) return true;
    DeleteFileA(tmp.c_str());
    return false;
}

bool move_file(const std::string& from, const std::string& to) {
    return MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

namespace {
bool holds(const std::string& path, const std::vector<unsigned char>& data) {
    std::vector<unsigned char> d;
    return read_file(path, d) && d == data;
}
}  // namespace

std::string aside_name(const std::string& backup) {
    for (int n = 2;; ++n) {
        std::string name = backup + "-" + std::to_string(n);
        if (!file_exists(name)) return name;
    }
}

bool keep_backup(const std::string& backup, const std::vector<unsigned char>& data) {
    if (file_exists(backup)) {
        if (holds(backup, data)) return true;
        if (!move_file(backup, aside_name(backup))) return false;
    }
    return write_file(backup, data);
}

bool retire_backup(const std::string& backup, const std::vector<unsigned char>& now) {
    if (!file_exists(backup)) return true;
    return holds(backup, now) ? DeleteFileA(backup.c_str()) != 0 : move_file(backup, aside_name(backup));
}
