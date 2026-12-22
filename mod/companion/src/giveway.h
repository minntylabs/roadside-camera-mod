// When the settings window makes way for the game (Linux only): once the
// player has gone to the game, a mod window lying over or under the game's
// picture is minimised. Wine can keep a window order of its own in which the
// mod is still above the game, and then hands it clicks meant for the game.
// Only the decision is here, without any windows; window.cpp looks and acts.
#pragma once
#include <cstdint>

// What is on the screen at one moment.
struct FrontLook {
    bool mod_in_front = false;    // the window with the keyboard is the mod's, its message boxes included
    bool game_in_front = false;   // ... or the game's; neither: another program's
    bool overlap = false;         // the mod's window and that game window share a part of the screen
    bool minimized = false;       // the mod's window is minimised
    bool dialog = false;          // the mod has a message box open
};

class GiveWay {
public:
    // The game must stay in front this long: a passing change of windows doesn't count.
    static const uint64_t SETTLE_MS = 200;

    explicit GiveWay(bool wine) : wine_(wine) {}
    // Called several times a second. True: minimise the mod's window now.
    bool look(const FrontLook& now, uint64_t ms);

private:
    bool wine_;
    bool used_ = false;           // the mod was in front since its window opened or came back
    bool game_before_ = false;    // the game was in front at the last look
    uint64_t game_since_ = 0;     // ... and has been since then
};
