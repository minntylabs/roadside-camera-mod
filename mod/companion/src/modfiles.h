// The mod's game files for the life of roadside.exe: installed while it
// runs, removed when it ends. Every exit path the program can catch
// (window closed, Windows logging off or shutting down, console closed,
// end of WinMain) calls remove_at_exit(); only the first call does
// anything, and it waits for an install still being written. After a
// crash the files stay: the next start of roadside.exe takes them over
// (and removes them when it ends), or the player deletes them by hand
// (README_PLAYER "If the mod crashed").
#pragma once
#include "installer.h"
#include <windows.h>
#include <string>

class ModFiles {
public:
    explicit ModFiles(std::string mod_dir);
    ~ModFiles();
    ModFiles(const ModFiles&) = delete;
    ModFiles& operator=(const ModFiles&) = delete;

    // Game folder and whether the mod's camera file is in it (looks again).
    InstallState state();
    // Writes the files for `slots`. False if it failed or the program is ending.
    bool install(const SlotNames& slots, const Report& say);
    // Removes the files (once; later calls do nothing).
    void remove_at_exit(const Report& say);
    // The program ends but the files stay (Linux hand-off, proton.h):
    // later remove_at_exit() calls do nothing.
    void keep_at_exit();

private:
    std::string mod_dir_;
    CRITICAL_SECTION lock_;
    bool ended_ = false;
};
