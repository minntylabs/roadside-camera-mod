// Linux / Steam Deck (Proton) support. On Linux, Steam starts the game
// with "wineserver -w" first: it waits until every program in the game's
// Wine session has ended, roadside.exe included, so the game would never
// start while the mod's window is open. Instead the mod watches for Steam
// starting the game, then hands off: it starts reopen_linux.sh (a Linux
// script in its folder), closes with its files left in the game, and the
// script reopens it once the game runs. Windows: nothing here applies.
#pragma once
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

// Starts reopen_linux.sh in `mod_dir`. On failure returns false with `why` set.
bool start_reopen(const std::string& mod_dir, std::string& why);
