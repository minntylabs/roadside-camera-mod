// The settings window of roadside.exe: Launch game, which camera type
// each replay camera slot shows, the camera types and the log. The mod's
// game files are installed while the window is open and removed when it
// closes. Every change is saved (roadside.ini, cameras.ini) at once and
// handed to the camera thread (engine.h).
#pragma once
#include "activity.h"
#include "engine.h"
#include "modfiles.h"
#include "settings.h"
#include <windows.h>
#include <string>

struct WindowSetup {
    std::string dir;        // the program's folder (camera file, roadside.ini)
    std::string ini;        // roadside.ini path
    std::string cams_ini;   // cameras.ini path (slots, camera types)
    Activity* log;
    Engine* engine;
    ModFiles* files;        // the mod's game files (install / remove)
    Settings settings;      // settings at start
    bool reopened = false;  // started again by reopen_linux.sh after the game started (proton.h)
    bool start_minimized = false;  // open minimised without taking the keyboard
    int start_tab = 0;      // tab shown first (tests, screenshots)
    double quit_after = 0;  // > 0: close by itself after this many seconds (tests)
};

// Shows the window and runs until it is closed. Returns the exit code.
int run_window(HINSTANCE inst, const WindowSetup& setup);
