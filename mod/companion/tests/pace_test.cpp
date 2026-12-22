// Offline check of how often the game's memory is searched (searchpace.h),
// no game needed: pace_test.exe
// Runs the camera thread's loop on a made-up clock, with searches in the
// background that take as long as in the game. Also: when the zoom is written (frameclock.h).
#include "../src/frameclock.h"
#include "../src/searchpace.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
const double SEARCH_SECS = 1.0, STEP = 0.016;

int failed = 0;
void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

enum class Data { Zeros, Race, Roam };
using Place = SearchPace::Place;

struct Loop {
    SearchPace pace;
    double now = 1000;
    bool have_clock = true;      // the game's clock can be read
    bool paused = false;         // ...and stands still
    bool known = false;          // a camera is known
    Place place = Place::Outside;
    double clock = 500;
    std::vector<double> waits;   // before each search of the last run(): since the one before, or the run's start
    double search_end = 0;
    // Returns the number of searches started.
    int run(double secs, Data data) {
        waits.clear();
        double from = now;
        for (const double end = now + secs; now < end; now += STEP) {
            if (!paused) clock += STEP;
            pace.telemetry(data != Data::Zeros, data == Data::Race);
            pace.game_clock(now, have_clock, float(clock), place);
            const bool searching = now < search_end;
            if (searching) from = now;
            if (!pace.due(now, searching, known)) continue;
            waits.push_back(now - from);
            search_end = now + SEARCH_SECS, from = now;
        }
        return int(waits.size());
    }
    // Did the last run() search at once, `tries` times, with growing gaps?
    bool one_event(int tries) const {
        if (int(waits.size()) != tries || waits[0] > 0.1) return false;
        for (int k = 1; k < tries; ++k)
            if (std::fabs(waits[k] - SearchPace::GAPS[k - 1]) > 0.1) return false;
        return true;
    }
};

// A game at `fps` whose clock runs at `speed` and, with `hiccups`, skips a
// frame and repeats one later, looked at every 1.5 ms.
struct Frames {
    FrameClock fc;
    double now = 0, car = 100;   // car: the time the car is drawn at
    double worst_early = 1, worst_late = 1;   // share of a frame between a write and the frames around it
    double worst_uneven = 0;     // s: change of (time written for - car time) from frame to frame
    int missed = 0;              // frames without a write of their own
    void run(double secs, double fps, double speed, bool hiccups) {
        const double frame = 1 / fps;
        double ahead = 0, last_error = 0;
        const int count = int(secs * fps);
        for (int n = 0; n < count; ++n) {
            const double begin = now;
            car += speed * frame;
            if (hiccups && n % 40 == 20) ahead = frame;
            if (hiccups && n % 40 == 35) ahead = 0.0001;   // the clock hardly moves: a repeat
            int writes = 0;
            for (; now < begin + frame; now += 0.0015)
                if (fc.step(now, car + ahead)) {
                    ++writes;
                    if (n < 30) continue;   // settling
                    worst_early = std::min(worst_early, (now - begin) / frame);
                    worst_late = std::min(worst_late, (begin + frame - now) / frame);
                }
            now = begin + frame;
            const double error = fc.at() - (car + speed * frame);
            if (n > 30) worst_uneven = std::max(worst_uneven, std::fabs(error - last_error)), missed += writes != 1;
            last_error = error;
        }
    }
};

void check_frames() {
    for (double fps : {30.0, 60.0, 144.0}) {
        Frames f;
        f.run(20, fps, 1, true);
        std::printf("      %.0f fps: zoom uneven by up to %.2f ms (a clock hiccup: %.1f ms), %d frames missed\n", fps,
                    f.worst_uneven * 1000, 1000 / fps, f.missed);
        check("one write per frame, well away from the game's reads", f.missed == 0 && f.worst_early > 0.3 && f.worst_late > 0.2);
        check("clock hiccups hardly show", f.worst_uneven < 0.1 / fps);
    }
    Frames f;
    f.run(5, 60, 1, false), f.worst_uneven = 0;
    f.run(5, 60, -4, false);
    check("rewind: followed evenly", f.worst_uneven < 0.002 && std::fabs(f.fc.at() - f.car) < 0.1);
    f.run(5, 60, 0.25, false), f.worst_uneven = 0;
    f.run(5, 60, 0.25, false);
    check("slow motion: followed evenly", f.worst_uneven < 0.001 && std::fabs(f.fc.at() - f.car) < 0.02);
    f.car = 20, f.run(1.0 / 60, 60, 1, false);
    check("cut to another time: followed at once", std::fabs(f.fc.at() - f.car) < 0.02);
    int writes = 0;
    for (double end = f.now + 1; f.now < end; f.now += 0.016) writes += f.fc.step(f.now, f.car);
    check("paused: the shot can still change", writes > 40);
}

void check_replays() {
    const int all = SearchPace::TRIES, few = SearchPace::TRIES_KNOWN;
    Loop l;
    check("just started, no replay of the latest race: no search", l.run(600, Data::Zeros) == 0);
    l.place = Place::Within;
    check("a replay opens: a search at once, then a few with growing gaps", l.run(30, Data::Zeros) == all && l.one_event(all));
    const int spare = l.run(600, Data::Zeros);
    check("it plays and no camera is known: one search every 30 s",
          spare >= 18 && spare <= 20 && *std::min_element(l.waits.begin() + 1, l.waits.end()) > SearchPace::SPARE_GAP - 0.1);
    l.paused = true, l.run(1.5, Data::Zeros), l.run(30, Data::Zeros);
    check("long pause: no more after the first few", l.run(3600, Data::Zeros) == 0);
    l.paused = false;
    check("it plays on: a few again", l.run(25, Data::Zeros) == all && l.one_event(all));

    l.known = true, l.run(5, Data::Zeros);
    check("a camera is known (the game's own in use all along): no search", l.run(3600, Data::Zeros) == 0);
    l.paused = true;
    check("...paused: a few, fewer than without", l.run(600, Data::Zeros) == few);
    l.paused = false;
    check("...plays on: the same", l.run(600, Data::Zeros) == few && l.one_event(few));
    l.clock -= 100;
    check("...clock jumps back (Restart): the same", l.run(600, Data::Zeros) == few && l.one_event(few));
    l.pace.camera_lost();
    check("...the camera in use is lost: the same", l.run(600, Data::Zeros) == few && l.one_event(few));
    l.pace.camera_lost(), l.run(0.5, Data::Zeros), l.pace.camera_found();
    check("...one of ours is found: no more", l.run(600, Data::Zeros) == 0 && !l.pace.expecting(l.now));
    l.known = false, l.run(0.3, Data::Zeros), l.known = true;
    check("...one failed look at it: no search", l.run(60, Data::Zeros) == 0);
    l.known = false;
    check("...no camera left: the full number", l.run(25, Data::Zeros) == all);

    l.known = true, l.run(5, Data::Zeros), l.clock -= 0.5;
    check("clock back a little (Rewind): no search", l.run(20, Data::Zeros) == 0);
    l.have_clock = false, l.run(0.1, Data::Zeros), l.have_clock = true;
    check("one failed clock read: none", l.run(20, Data::Zeros) == 0);
    l.paused = true, l.run(0.5, Data::Zeros), l.paused = false;
    check("clock halts for half a second (the game stutters): none", l.run(20, Data::Zeros) == 0);
    l.paused = true, l.run(60, Data::Zeros), l.have_clock = false, l.run(0.1, Data::Zeros), l.have_clock = true;
    check("one failed clock read in a pause: none", l.run(20, Data::Zeros) == 0);
    l.paused = false, l.run(60, Data::Zeros);

    l.have_clock = false, l.run(3, Data::Zeros);
    check("loading screen (no clock): no search", l.run(60, Data::Zeros) == 0);
    l.have_clock = true;
    check("...over: a search at once", l.run(20, Data::Zeros) == few && l.one_event(few));
    l.paused = true, l.known = false, l.run(30, Data::Zeros);
    check("left to the menus, clock standing within the race: no more after the first few", l.run(3600, Data::Zeros) == 0);
    l.place = Place::Outside;
    check("replay over, clock standing at its end: none", l.run(3600, Data::Zeros) == 0);
    l.paused = false;
    check("another race's replay: none", l.run(600, Data::Zeros) == 0);
    l.pace.camera_lost(), l.clock -= 100;
    check("...camera lost, restarted: none either", l.run(60, Data::Zeros) == 0);
    l.place = Place::Start;
    check("the latest race's replay again: a search at once", l.run(25, Data::Zeros) == all && l.one_event(all));

    l.pace.camera_lost();
    check("camera lost: a search at once", l.pace.due(l.now, false, false));
    check("a search too short to be seen running: still a rest after it", !l.pace.due(l.now + STEP, false, false));
    l.clock -= 50, l.pace.game_clock(l.now, true, float(l.clock), Place::Within);
    check("Restart during a search: not before that ends...", !l.pace.due(l.now + STEP, true, false));
    check("...then at once", l.pace.due(l.now + 2 * STEP, false, false));
}

// The clock is within the latest race whatever happens, the hardest case.
void check_races() {
    Loop l;
    l.place = Place::Within;
    check("racing: no search", l.run(100, Data::Race) == 0);
    l.paused = true;
    check("...paused: none", l.run(60, Data::Zeros) == 0 && l.pace.racing());
    l.paused = false, l.run(60, Data::Race), l.clock -= 25;
    check("...rewinding as far as the game allows: none", l.run(3, Data::Zeros) == 0);
    l.run(20, Data::Race), l.clock -= 15;
    check("...rewinding again: none", l.run(3, Data::Zeros) == 0);
    l.run(20, Data::Race), l.have_clock = false, l.run(3, Data::Zeros), l.have_clock = true;
    check("...the clock unreadable for a while: none", l.run(3, Data::Zeros) == 0);
    l.run(60, Data::Race), l.place = Place::Start;
    check("paused right after the start: none", l.run(1, Data::Zeros) == 0);
    l.run(20, Data::Race), l.clock -= 20;
    check("short race over, its replay opens: a search at once", l.run(1, Data::Zeros) == 1 && l.waits[0] < 0.1);
    l.place = Place::Within, l.run(100, Data::Race), l.clock -= 90;
    check("long race over, the replay's very start missed: a search at once", l.run(1, Data::Zeros) == 1 && l.waits[0] < 0.1);
    l.run(60, Data::Race), l.run(1, Data::Roam);
    check("driving outside an event: no search", l.run(60, Data::Roam) == 0);
    check("...and the race is over", l.run(8, Data::Zeros) >= 3);
}
}  // namespace

int main() {
    check_frames();
    check_replays();
    check_races();
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
