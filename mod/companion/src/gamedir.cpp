#include "gamedir.h"
#include "files.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <vector>

namespace {
const char* GAME_EXE = "forzahorizon6.exe";
const char* SAVED = "\\game_folder.txt";

std::string parent(const std::string& p) {
    size_t k = p.find_last_of("\\/");
    return k == std::string::npos ? "" : p.substr(0, k);
}

// Folder of the running game, via its process image path.
std::string running_game_folder() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return "";
    PROCESSENTRY32 e{};
    e.dwSize = sizeof e;
    std::string dir;
    for (BOOL ok = Process32First(snap, &e); ok; ok = Process32Next(snap, &e)) {
        if (_stricmp(e.szExeFile, GAME_EXE) != 0) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        if (!h) break;
        char path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameA(h, 0, path, &n)) dir = parent(std::string(path, n));
        CloseHandle(h);
        break;
    }
    CloseHandle(snap);
    return dir;
}

std::string steam_path() {
    char buf[MAX_PATH];
    DWORD n = sizeof buf;
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ,
                     nullptr, buf, &n) == ERROR_SUCCESS)
        return buf;
    n = sizeof buf;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath",
                     RRF_RT_REG_SZ, nullptr, buf, &n) == ERROR_SUCCESS)
        return buf;
    return "C:\\Program Files (x86)\\Steam";
}

// Steam library folders: the Steam folder plus every "path" in libraryfolders.vdf.
std::vector<std::string> steam_libraries() {
    std::string steam = steam_path();
    std::vector<std::string> libs{steam};
    std::ifstream f(steam + "\\steamapps\\libraryfolders.vdf");
    std::string line;
    while (std::getline(f, line)) {
        size_t k = line.find("\"path\"");
        if (k == std::string::npos) continue;
        size_t a = line.find('"', k + 6), b = line.rfind('"');
        if (a == std::string::npos || b <= a) continue;
        std::string p, raw = line.substr(a + 1, b - a - 1);
        for (size_t i = 0; i < raw.size(); ++i) {  // undo VDF "\\" escaping
            if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == '\\') ++i;
            p += raw[i];
        }
        libs.push_back(p);
    }
    return libs;
}
}  // namespace

std::string exe_folder() {
    char p[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string dir = parent(std::string(p, n));
    return dir.empty() ? "." : dir;
}

bool is_game_folder(const std::string& dir) {
    return GetFileAttributesA((dir + "\\" + GAME_EXE).c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool save_game_folder(const std::string& mod_dir, const std::string& game) {
    return write_file(mod_dir + SAVED, std::vector<unsigned char>(game.begin(), game.end()));
}

std::string saved_game_folder(const std::string& mod_dir) {
    std::ifstream f(mod_dir + SAVED);
    std::string dir;
    std::getline(f, dir);
    return !dir.empty() && is_game_folder(dir) ? dir : "";
}

std::string find_game_folder(const std::string& start) {
    for (std::string d = start; !d.empty(); d = parent(d))
        if (is_game_folder(d)) return d;
    std::string run = running_game_folder();
    if (!run.empty() && is_game_folder(run)) return run;
    for (const auto& lib : steam_libraries()) {
        std::string d = lib + "\\steamapps\\common\\ForzaHorizon6";
        if (is_game_folder(d)) return d;
    }
    return saved_game_folder(start);
}
