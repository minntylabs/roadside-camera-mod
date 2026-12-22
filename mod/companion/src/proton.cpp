// Linux / Steam Deck (Proton) support (proton.h).
#include "proton.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {
// Steam's launcher process for the game (its "reaper"), visible in Linux's
// process list (/proc, which Wine shows as Z:\proc).
const char* LAUNCH_MARK = "SteamLaunch AppId=2483190";

// Linux process ids of the programs with `mark` in their command line.
std::set<std::string> linux_programs(const std::string& mark) {
    std::set<std::string> ids;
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
        if (std::strstr(buf, mark.c_str())) ids.insert(fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return ids;
}

std::wstring wide(const std::string& s, UINT code_page) {
    int n = MultiByteToWideChar(code_page, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(code_page, 0, s.c_str(), -1, &w[0], n);
    w.resize(n ? n - 1 : 0);
    return w;
}

// Linux path (UTF-8) for a Windows one ("" if Wine can't say).
std::string unix_path(const std::string& win) {
    using Fn = char*(CDECL*)(LPCWSTR);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "wine_get_unix_file_name"));
    char* u = fn ? fn(wide(win, CP_ACP).c_str()) : nullptr;
    if (!u) return "";
    std::string out = u;
    HeapFree(GetProcessHeap(), 0, u);
    return out;
}

const char* LAUNCHER = "roadside_linux_launcher";
const char* REOPEN_SCRIPT = "/reopen_linux.sh";
const DWORD ANSWER_MS = 15000, LOOK_MS = 20, LOOK_AROUND_MS = 1000;

// The line of text in `file`, or "" as long as it is not complete.
std::string line_in(const std::string& file) {
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return "";
    char buf[1024];
    const std::string text(buf, std::fread(buf, 1, sizeof buf, f));
    std::fclose(f);
    const size_t end = text.find('\n');
    return end == std::string::npos ? "" : text.substr(0, end);
}

// Runs the launcher, which answers in `file`. "" if it is running, else why not.
std::string run_launcher(const std::string& launcher, const char* option, const std::string& file) {
    const std::string unix_file = unix_path(file);
    if (unix_file.empty()) return "could not find the Linux path of a temporary file";
    std::wstring cmd = L"\"" + wide(launcher, CP_ACP) + L"\" " + wide(option, CP_ACP) + L" \"" + wide(unix_file, CP_UTF8) + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(wide(launcher, CP_ACP).c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return std::string("could not start ") + LAUNCHER + " (error " + std::to_string(GetLastError()) + ")";
    if (pi.hThread) CloseHandle(pi.hThread);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    return "";
}
}  // namespace

std::string wine_version() {
    using Fn = const char*(CDECL*)();
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version"));
    return fn ? fn() : "";
}

bool under_proton() { return !wine_version().empty(); }

bool LaunchWatch::new_launch(bool game_running) {
    std::set<std::string> now = linux_programs(LAUNCH_MARK);
    if (game_running) {
        seen_.insert(now.begin(), now.end());
        return false;
    }
    for (const std::string& id : now)
        if (!seen_.count(id)) return true;
    return false;
}

HandoffAnswer hand_off(Handoff what, const std::string& mod_dir) {
    HandoffAnswer a;
    a.what = what;
    const std::string launcher = mod_dir + "\\" + LAUNCHER;
    if (GetFileAttributesA(launcher.c_str()) == INVALID_FILE_ATTRIBUTES) {
        a.why = std::string(LAUNCHER) + " is missing from the mod's folder";
        return a;
    }
    // Wine gives no process to wait for when it starts a Linux program, no
    // exit code and, to a program without a console, no output either: so
    // the launcher writes its answer to a file.
    char dir[MAX_PATH], file[MAX_PATH];
    if (!GetTempPathA(sizeof dir, dir) || !GetTempFileNameA(dir, "rcm", 0, file)) {
        a.why = "could not make a temporary file";
        return a;
    }
    const bool reopen = what == Handoff::Reopen;
    // A script from an earlier start of the game may still be ending.
    const std::set<std::string> before = reopen ? linux_programs(REOPEN_SCRIPT) : std::set<std::string>();

    a.why = run_launcher(launcher, reopen ? "--reopen-later" : "--start-game", file);
    if (a.why.empty()) {
        const DWORD start = GetTickCount();
        DWORD looked = start;
        std::string answer;
        while (answer.empty() && GetTickCount() - start < ANSWER_MS) {
            Sleep(LOOK_MS);
            answer = line_in(file);
            // No answer, but the script is there: that is what counts.
            if (reopen && answer.empty() && GetTickCount() - looked >= LOOK_AROUND_MS) {
                looked = GetTickCount();
                for (const std::string& id : linux_programs(REOPEN_SCRIPT))
                    if (!before.count(id)) answer = "ok";
            }
        }
        a.ok = answer == "ok";
        a.answered = !answer.empty();
        if (!a.ok) a.why = a.answered ? answer : std::string(LAUNCHER) + " did not answer";
    }
    DeleteFileA(file);
    return a;
}

namespace {
struct Request {
    HWND window;
    UINT message;
    Handoff what;
    std::string mod_dir;
};

DWORD WINAPI request_thread(LPVOID p) {
    std::unique_ptr<Request> r(static_cast<Request*>(p));
    auto answer = std::make_unique<HandoffAnswer>(hand_off(r->what, r->mod_dir));
    if (PostMessageA(r->window, r->message, 0, reinterpret_cast<LPARAM>(answer.get()))) answer.release();
    return 0;
}
}  // namespace

bool request_handoff(HWND window, UINT message, Handoff what, const std::string& mod_dir) {
    auto* r = new Request{window, message, what, mod_dir};
    HANDLE t = CreateThread(nullptr, 0, request_thread, r, 0, nullptr);
    if (t) CloseHandle(t);
    else delete r;
    return t != nullptr;
}
