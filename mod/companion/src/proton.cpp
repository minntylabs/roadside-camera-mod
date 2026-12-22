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

const char* LAUNCHER = "roadside_linux_launcher";
const DWORD ANSWER_MS = 5000;

// The launcher's one line of output in `file`, or "" if there is none yet.
std::string answer_in(HANDLE file) {
    char buf[1024];
    DWORD n = 0;
    SetFilePointer(file, 0, nullptr, FILE_BEGIN);
    if (!ReadFile(file, buf, sizeof buf, &n, nullptr)) return "";
    const std::string text(buf, n);
    const size_t end = text.find('\n');
    return end == std::string::npos ? "" : text.substr(0, end);
}

// Has the Linux launcher in `mod_dir` do `option`, which starts a program
// outside this Wine session. False with `why` set if it did not work.
bool ask_launcher(const std::string& mod_dir, const char* option, std::string& why) {
    const std::string launcher = mod_dir + "\\" + LAUNCHER;
    if (GetFileAttributesA(launcher.c_str()) == INVALID_FILE_ATTRIBUTES) {
        why = std::string(LAUNCHER) + " is missing from the mod's folder";
        return false;
    }
    // Wine gives no process to wait for when it starts a Linux program, and
    // no exit code: it answers in a file, which is its output.
    char dir[MAX_PATH], name[MAX_PATH];
    if (!GetTempPathA(sizeof dir, dir) || !GetTempFileNameA(dir, "rcm", 0, name)) {
        why = "could not make a temporary file";
        return false;
    }
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    HANDLE out = CreateFileA(name, GENERIC_WRITE, share, &inherit, OPEN_EXISTING, 0, nullptr);
    HANDLE in = CreateFileA(name, GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
    std::string answer;
    if (out != INVALID_HANDLE_VALUE && in != INVALID_HANDLE_VALUE) {
        std::string cmd = "\"" + launcher + "\" " + option;
        STARTUPINFOA si{};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = si.hStdError = out;
        PROCESS_INFORMATION pi{};
        if (CreateProcessA(launcher.c_str(), &cmd[0], nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
            if (pi.hThread) CloseHandle(pi.hThread);
            if (pi.hProcess) CloseHandle(pi.hProcess);
            const DWORD start = GetTickCount();
            while ((answer = answer_in(in)).empty() && GetTickCount() - start < ANSWER_MS) Sleep(10);
            if (answer.empty()) answer = std::string(LAUNCHER) + " did not answer";
        } else {
            answer = std::string("could not start ") + LAUNCHER + " (error " + std::to_string(GetLastError()) + ")";
        }
    } else {
        answer = "could not open a temporary file";
    }
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
    DeleteFileA(name);
    if (answer == "ok") return true;
    why = answer;
    return false;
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

bool start_reopen(const std::string& mod_dir, std::string& why) { return ask_launcher(mod_dir, "--reopen-later", why); }

bool start_game_detached(const std::string& mod_dir, std::string& why) { return ask_launcher(mod_dir, "--start-game", why); }
