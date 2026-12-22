// Access to the running game's memory: find the process, read and write
// data. No code injection and no code patches (the game checks its code).
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>

// The process id of forzahorizon6.exe, 0 if it is not running (without opening it).
DWORD game_pid();
inline bool game_running() { return game_pid() != 0; }

class GameProcess {
public:
    ~GameProcess();
    // Opens forzahorizon6.exe; false if it is not running or access is refused.
    bool open();
    bool open(DWORD pid);   // a given process (tests)
    DWORD pid() const { return pid_; }
    // Is the opened game still running?
    bool alive() const;
    bool read(uint64_t addr, void* out, size_t n) const;
    bool write(uint64_t addr, const void* in, size_t n) const;
    template <class T> bool get(uint64_t addr, T& v) const { return read(addr, &v, sizeof v); }
    template <class T> bool put(uint64_t addr, const T& v) const { return write(addr, &v, sizeof v); }
    HANDLE handle() const { return h_; }
    // Where the game's program is loaded; its fixed places (gameaddr.h) count from there.
    uint64_t base() const;

private:
    HANDLE h_ = nullptr;
    DWORD pid_ = 0;
    mutable uint64_t base_ = 0;   // found on first use
};
