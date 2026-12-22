// Linux / Steam Deck (Proton) support (proton.h).
#include "proton.h"

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
// Steam's launcher process for the game (its "reaper"), visible in Linux's
// process list (/proc, which Wine shows as Z:\proc).
const char* LAUNCH_MARK = "SteamLaunch AppId=2483190";

// Linux process ids of Steam's game launches running now.
std::vector<std::string> launches() {
    std::vector<std::string> ids;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("Z:\\proc\\*", &fd);
    if (h == INVALID_HANDLE_VALUE) return ids;
    do {
        if (fd.cFileName[0] < '0' || fd.cFileName[0] > '9') continue;
        std::string path = std::string("Z:\\proc\\") + fd.cFileName + "\\cmdline";
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) continue;
        char buf[4096];
        size_t n = std::fread(buf, 1, sizeof buf - 1, f);
        std::fclose(f);
        for (size_t i = 0; i < n; ++i)
            if (!buf[i]) buf[i] = ' ';   // arguments are separated by zero bytes
        buf[n] = 0;
        if (std::strstr(buf, LAUNCH_MARK)) ids.push_back(fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return ids;
}

// Linux path for a Windows one ("" if Wine can't say).
std::string unix_path(const std::string& win) {
    using Fn = char*(CDECL*)(LPCWSTR);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "wine_get_unix_file_name"));
    if (!fn) return "";
    int n = MultiByteToWideChar(CP_ACP, 0, win.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, win.c_str(), -1, &w[0], n);
    char* u = fn(w.c_str());
    if (!u) return "";
    std::string out = u;
    HeapFree(GetProcessHeap(), 0, u);
    return out;
}
}  // namespace

std::string wine_version() {
    using Fn = const char*(CDECL*)();
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version"));
    return fn ? fn() : "";
}

bool under_proton() { return !wine_version().empty(); }

bool LaunchWatch::new_launch(bool game_running) {
    std::vector<std::string> now = launches();
    if (game_running) {
        seen_.insert(now.begin(), now.end());
        return false;
    }
    for (const std::string& id : now)
        if (!seen_.count(id)) return true;
    return false;
}

bool start_reopen(const std::string& mod_dir, std::string& why) {
    std::string script = mod_dir + "\\reopen_linux.sh";
    if (GetFileAttributesA(script.c_str()) == INVALID_FILE_ATTRIBUTES) {
        why = "reopen_linux.sh is missing from the mod's folder";
        return false;
    }
    std::string unix_script = unix_path(script);
    if (unix_script.empty()) {
        why = "could not find the Linux path of the mod's folder";
        return false;
    }
    // Wine runs Linux programs directly when asked to start one.
    std::wstring cmd = L"sh \"";
    int n = MultiByteToWideChar(CP_UTF8, 0, unix_script.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, unix_script.c_str(), -1, &w[0], n);
    cmd += w.c_str();
    cmd += L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(L"Z:\\bin\\sh", &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        why = "could not start reopen_linux.sh (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    // The script detaches at once; let it, so it is out before we close.
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
