// Offline check of when the settings window makes way for the game
// (giveway.h) and when it counts as stuck behind it (focushelp.h), no
// windows needed: giveway_test.exe
#include "../src/focushelp.h"
#include "../src/giveway.h"
#include <cstdio>

namespace {
int failed = 0;
void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

enum class Front { Mod, Game, Other };

// A mod window over the game's, looked at every 100 ms.
struct Desk {
    explicit Desk(bool wine = true) : way(wine) {}
    GiveWay way;
    uint64_t ms = 5000;
    bool overlap = true, minimized = false, dialog = false;
    int times = 0;   // minimised so often
    // Returns the ms until the window was minimised, or -1.
    int stay(Front f, int for_ms) {
        for (const uint64_t from = ms; ms < from + uint64_t(for_ms);) {
            FrontLook l;
            l.mod_in_front = f == Front::Mod, l.game_in_front = f == Front::Game;
            l.overlap = overlap && !minimized, l.minimized = minimized, l.dialog = dialog;
            const bool go = way.look(l, ms);
            ms += 100;
            if (go) {
                minimized = true, ++times;
                return int(ms - 100 - from);
            }
        }
        return -1;
    }
};
}  // namespace

int main() {
    {
        Desk d;
        check("stays while the player uses it", d.stay(Front::Mod, 60000) < 0);
        const int after = d.stay(Front::Game, 5000);
        check("minimised soon after going to the game", after >= 200 && after <= 300);
        check("only once", d.stay(Front::Game, 60000) < 0 && d.times == 1);
        d.minimized = false;
        check("brought back, not in front yet: stays", d.stay(Front::Game, 1000) < 0);
        check("brought back: stays while used", d.stay(Front::Mod, 60000) < 0);
        check("minimised again when the player next goes to the game", d.stay(Front::Game, 1000) >= 0 && d.times == 2);
    }
    {
        Desk d(false);
        d.stay(Front::Mod, 1000);
        check("Windows: never", d.stay(Front::Game, 60000) < 0);
    }
    {
        Desk d;
        d.stay(Front::Mod, 1000);
        d.overlap = false;
        check("beside the game or on another screen: stays", d.stay(Front::Game, 60000) < 0);
        d.overlap = true;
        check("the game's window grows over it: minimised", d.stay(Front::Game, 1000) >= 0);
    }
    {
        Desk d;
        d.stay(Front::Mod, 1000);
        check("another program: stays", d.stay(Front::Other, 60000) < 0);
        check("from there to the game: minimised", d.stay(Front::Game, 1000) >= 200);
    }
    {
        Desk d;
        bool stays = true;
        for (int i = 0; i < 50; ++i) stays = d.stay(Front::Mod, 300) < 0 && d.stay(Front::Game, 200) < 0 && stays;
        check("the game in front for a moment only: stays", stays);
    }
    {
        Desk d;
        d.stay(Front::Mod, 1000);
        d.dialog = true;
        check("a message box is open: stays, also behind the game",
              d.stay(Front::Mod, 5000) < 0 && d.stay(Front::Game, 5000) < 0);
        d.dialog = false;
        check("message box closed, back to the game: minimised",
              d.stay(Front::Mod, 1000) < 0 && d.stay(Front::Game, 1000) >= 0);
    }
    {
        Desk d;
        d.minimized = true;   // reopened while the game starts
        check("opened minimised: nothing to do", d.stay(Front::Game, 60000) < 0);
        d.minimized = false;
        check("then brought back: stays, until the game again",
              d.stay(Front::Mod, 5000) < 0 && d.stay(Front::Game, 1000) >= 0);
    }
    {
        Desk d;
        check("never in front since it opened: stays", d.stay(Front::Game, 60000) < 0);
    }
    {
        StuckWatch w;
        unsigned beat = 0;
        int helped = 0;
        for (int i = 0; i < 100; ++i) helped += w.look(++beat, true);
        for (int i = 0; i < 50; ++i) helped += w.look(beat += i % 3 == 0, true);
        check("window thread alive or a little slow: not stuck", helped == 0);
        for (int i = 0; i < 100; ++i) helped += w.look(beat, false);
        check("stands still without the game in front: left alone", helped == 0);
        for (int i = 0; i < 100; ++i) helped += w.look(beat, true);
        check("stands still behind the game: helped, once", helped == 1);
        helped += w.look(++beat, true);
        for (int i = 0; i < 100; ++i) helped += w.look(beat, true);
        check("the next time: helped again", helped == 2);
    }
    std::printf(failed ? "%d FAILED\n" : "all ok\n", failed);
    return failed != 0;
}
