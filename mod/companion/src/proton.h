// Linux / Steam Deck (Proton) support. On Linux, Steam starts the game
// with "wineserver -w" first: it waits until every program in the game's
// Wine session has ended, roadside.exe included, so the game would never
// start while the mod's window is open. Instead the mod watches for Steam
// starting the game, then hands off: it starts reopen_linux.sh (a Linux
// script in its folder), closes with its files left in the game, and the
// script reopens it once the game runs. Windows: nothing here applies.
#pragma once
#include <windows.h>
#include <set>
#include <string>

// Running under Wine / Proton?
bool under_proton();
// Which Wine that is, e.g. "10.0"; empty on Windows.
std::string wine_version();

// Spots Steam starting the game. Steam's launch processes stay for the
// whole game session, so ones already seen while the game ran (or that
// are just ending after it) are ignored.
class LaunchWatch {
public:
    // Called about once a second (gamewatch.h). True when a new game start is waiting.
    bool new_launch(bool game_running);

private:
    std::set<std::string> seen_;   // Linux process ids of launches to ignore
};

// What roadside_linux_launcher (in the mod's folder) does for this program:
// it starts a program that is not part of the game's Wine session and does
// not have Proton's settings.
enum class Handoff {
    // Asks Steam to start the game. Not by opening a steam:// link from here:
    // with Steam closed, Wine's stand-in Steam.exe then stays in the game's
    // Wine session for as long as Steam is open, and the game would never start.
    StartGame,
    // Starts reopen_linux.sh.
    Reopen,
};

struct HandoffAnswer {
    Handoff what = Handoff::StartGame;
    bool ok = false;
    bool answered = true;   // false: no word from the launcher; it may have worked
    std::string why;        // if not ok
};

// Does it and waits for the answer: a moment, but up to 15 s if none comes.
HandoffAnswer hand_off(Handoff what, const std::string& mod_dir);

// The same on a thread of its own, so that the window never freezes: posts
// `message` to `window` with lParam = a new HandoffAnswer, which the window
// deletes. False if no thread could be started.
bool request_handoff(HWND window, UINT message, Handoff what, const std::string& mod_dir);
