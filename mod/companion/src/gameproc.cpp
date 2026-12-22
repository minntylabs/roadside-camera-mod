#include "gameproc.h"
#include <tlhelp32.h>
#include <cwchar>

static DWORD find_pid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    DWORD pid = 0;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
        if (_wcsicmp(e.szExeFile, exe) == 0) { pid = e.th32ProcessID; break; }
    }
    CloseHandle(snap);
    return pid;
}

DWORD game_pid() { return find_pid(L"forzahorizon6.exe"); }

GameProcess::~GameProcess() {
    if (h_) CloseHandle(h_);
}

bool GameProcess::open() { return open(game_pid()); }

bool GameProcess::open(DWORD pid) {
    if (h_) CloseHandle(h_), h_ = nullptr;
    pid_ = pid, base_ = 0;
    if (!pid_) return false;
    h_ = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
                     PROCESS_QUERY_INFORMATION, FALSE, pid_);
    return h_ != nullptr;
}

uint64_t GameProcess::base() const {
    if (base_) return base_;
    base_ = 0x140000000;   // the program's own preference
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W m{};
        m.dwSize = sizeof m;
        if (Module32FirstW(snap, &m) && m.modBaseAddr)   // the first module is the exe
            base_ = reinterpret_cast<uint64_t>(m.modBaseAddr);
        CloseHandle(snap);
    }
    return base_;
}

bool GameProcess::alive() const {
    DWORD code = 0;
    return h_ && GetExitCodeProcess(h_, &code) && code == STILL_ACTIVE;
}

bool GameProcess::read(uint64_t addr, void* out, size_t n) const {
    SIZE_T got = 0;
    return ReadProcessMemory(h_, reinterpret_cast<LPCVOID>(addr), out, n, &got) && got == n;
}

bool GameProcess::write(uint64_t addr, const void* in, size_t n) const {
    SIZE_T put = 0;
    return WriteProcessMemory(h_, reinterpret_cast<LPVOID>(addr), in, n, &put) && put == n;
}
