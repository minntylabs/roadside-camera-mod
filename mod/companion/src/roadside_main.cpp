// roadside.exe: the Roadside Camera Mod for Forza Horizon 6, in one
// program with a settings window (window.h). Runs beside the game; reads
// and writes game DATA only (no injection, no code patches). It records
// the player's races (Data Out telemetry) and, in a replay, moves the
// replay camera type "Roadside" along the newest race line (engine.h).
// While it runs the mod's files are in the game (modfiles.h): installed
// when it opens with the game closed, removed when it ends.
// Settings: roadside.ini and cameras.ini next to the exe. Logs: in
// the folder logs next to it (activity.h).
//
// Options: --reopened (started again by reopen_linux.sh, proton.h);
// --minimized (open minimised, without taking the keyboard); --debug
// (log the car and Data Out once a second); --tab=N: show tab N first;
// a number: close after this many seconds (testing).
#include "activity.h"
#include "engine.h"
#include "gamedir.h"
#include "modfiles.h"
#include "proton.h"
#include "settings.h"
#include "version.h"
#include "window.h"

#include <windows.h>
#include <cstdlib>
#include <string>

namespace {
ModFiles* g_files = nullptr;
Activity* g_log = nullptr;

void remove_files() {
    if (g_files) g_files->remove_at_exit([](const std::string& m) { g_log->say(m); });
}

// Console closed, logoff or shutdown (when started from a console):
// Windows ends the program after this returns.
BOOL WINAPI on_console_event(DWORD) {
    remove_files();
    if (g_log) g_log->flush();
    return FALSE;
}

std::string log_heading() {
    const std::string wine = wine_version();
    return "==== Roadside Camera Mod " + mod_version() + ", " +
           (wine.empty() ? "on Windows" : "on Linux (Wine/Proton " + wine + ")") + " ====";
}
}  // namespace

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    // One copy at a time: a second one could not record (port taken) and
    // would fight the first over the camera.
    HANDLE once = CreateMutexA(nullptr, TRUE, "RoadsideCameraMod.Running");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxA(nullptr, "The Roadside Camera Mod is already running.", "Roadside Camera Mod",
                    MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    WindowSetup setup;
    bool debug = false;
    for (int i = 1; i < __argc; ++i) {
        std::string a = __argv[i];
        if (a == "--debug") debug = true;
        else if (a == "--reopened") setup.reopened = true;
        else if (a == "--minimized") setup.start_minimized = true;
        else if (a.rfind("--tab=", 0) == 0) setup.start_tab = std::atoi(a.c_str() + 6) - 1;
        else setup.quit_after = std::atof(__argv[i]);
    }
    setup.dir = exe_folder();
    setup.ini = setup.dir + "\\roadside.ini";
    setup.cams_ini = setup.dir + "\\cameras.ini";
    Activity log(setup.dir + "\\logs", log_heading(), setup.reopened);
    std::string warn;
    if (!setup.settings.style.load(setup.ini, warn)) log.say("no roadside.ini: default settings");
    setup.settings.style.save(setup.ini);   // adds settings new in this version, with their explanations
    setup.settings.cams = SlotConfig::defaults();
    if (!setup.settings.cams.load(setup.cams_ini, warn)) {
        log.say("no cameras.ini: default camera slots");
        setup.settings.cams.save(setup.cams_ini);
    }
    if (!warn.empty()) log.say(warn);
    if (setup.reopened) log.say("Reopened by reopen_linux.sh (Linux: the game started or closed).");

    Engine engine(setup.dir, log, setup.settings, debug);
    ModFiles files(setup.dir);
    g_files = &files, g_log = &log;
    SetConsoleCtrlHandler(on_console_event, TRUE);
    setup.log = &log;
    setup.engine = &engine;
    setup.files = &files;
    engine.start();
    int code = run_window(inst, setup);
    remove_files();   // in case the window ended some other way
    engine.stop();
    log.detail("the mod ends normally");   // not there: it was killed or crashed
    SetConsoleCtrlHandler(on_console_event, FALSE);
    g_files = nullptr;
    CloseHandle(once);
    return code;
}
