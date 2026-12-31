// Offline check of the game cameras' share of the viewing time
// (gamebalance.h), no game needed: share_test.exe <folder with a race line>
// Quick: plays the race line as ten replays, 20 steps a second. Two for each
// "Game camera shot length", one with pauses, rewinds and a restart, one in
// which the settings change. What is exact is checked exactly (how long shots
// are, which follow each other); the share only roughly, as chance moves it a
// lot in so few replays. What was shown is added up here, apart from the mod's count.
#include "../src/camtype.h"
#include "../src/pathstore.h"
#include "../src/spots.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace {
const double STEP = 0.05;
const int CAMS = 8;   // game cameras ticked
int failed = 0;
const char* LENGTHS[GAME_LENGTHS] = {"short", "medium", "long", "very long"};

void check(const char* what, bool ok) {
    if (!ok) std::printf("FAIL  %s\n", what), ++failed;
}

// What the viewer saw.
struct Seen {
    double game = 0, other = 0;           // s
    int shots = 0, repeats = 0;           // repeats: the same game camera twice running
    double shortest = 1e9, longest = 0;   // game camera shots that ran to their end (s); shortest: of cameras standing still
    int frozen = 0;                       // moving game cameras on screen after their movement ended
    std::map<std::string, int> cams;
    double share() const { return game + other > 0 ? game / (game + other) : 0; }
};

class Player {
public:
    Player(const RacePath& line, const Style& st) : spots_(line, st), line_(line) {
        double prog;
        Vec3 p;
        for (const GameCamChoice& c : st.game_cams)
            for (const auto& v : c.views) moves_[v.cam] = v.secs;
        while (!line.at_time(first_, prog, p)) first_ += STEP;
        for (last_ = first_; line.at_time(last_ + STEP, prog, p);) last_ += STEP;
        t_ = first_;
    }
    double length() const { return last_ - first_; }
    bool ended() const { return t_ >= last_; }
    void restart() { t_ = first_, have_ = false, last_cam_.clear(); }
    void play(double secs, Seen& seen) {
        for (int n = int(secs / STEP); n > 0 && !ended(); --n) {
            if (have_) (shot_.type == Shot::Game ? seen.game : seen.other) += STEP;
            step(STEP, &seen);
        }
    }
    void rewind(double secs) {
        for (int n = int(secs / STEP); n > 0 && t_ - 4 * STEP > first_; --n) step(-4 * STEP, nullptr);
        cut_short_ = true;
    }
    void pause(double secs) {
        for (int n = int(secs / STEP); n > 0; --n) step(0, nullptr);
    }
    double owed() const { return spots_.planner().balance().owed(); }

private:
    void step(double dt, Seen* seen) {
        now_ += STEP, t_ += dt;
        double prog;
        Vec3 car;
        Shot next;
        if (!line_.at_time(t_, prog, car) || !spots_.update(now_, t_, prog, next)) return;
        bool game = next.type == Shot::Game;
        if (seen) {
            if (have_ && shot_.type == Shot::Game && !cut_short_ && shot_.end_s < line_.length()) {   // the finish cuts shots short
                const double moves = moves_[shot_.game_cam];
                if (moves <= 0) seen->shortest = std::min(seen->shortest, t_ - began_);
                seen->longest = std::max(seen->longest, t_ - began_);
                seen->frozen += moves > 0 && t_ - began_ > std::max(moves, 3.0) + 0.2;
            }
            ++seen->shots;
            if (game) ++seen->cams[next.custom], seen->repeats += next.custom == last_cam_;
        }
        if (game) last_cam_ = next.custom;
        shot_ = next, have_ = true, cut_short_ = false, began_ = t_;
    }
    PathSpots spots_;
    const RacePath& line_;
    double first_ = 0, last_ = 0, t_ = 0, now_ = 1000, began_ = 0;
    Shot shot_;
    bool have_ = false, cut_short_ = false;
    std::string last_cam_;
    std::map<int, double> moves_;   // length of each game camera's movement (s, 0: stands still)
};

// Half of the game cameras' views stand still, the others move for 2-9 s.
Style style(int level, int length) {
    Style st;
    st.game_share = GAME_SHARE[level];
    st.game_secs = GAME_SECS[length];
    for (int k = 0; k < CAMS; ++k) st.game_cams.push_back({slot_game_name(k), {{2 * k, 0}, {2 * k + 1, 2.0 + k}}});
    return st;
}

void check_length(const RacePath& line, int length) {
    const Style st = style(GAME_SOMETIMES, length);
    Player p(line, st);
    Seen s;
    for (int n = 0; n < 2; ++n)
        for (p.restart(); !p.ended();) p.play(10, s);
    std::printf("%-9s: %4.1f%% of the time (25%% wanted), shots %.1f-%.1f s\n", LENGTHS[length], 100 * s.share(), s.shortest, s.longest);
    const SecsRange range = GAME_SECS[length];
    check("as long as chosen", s.shortest >= range.min - 0.1 && s.longest > 0 && s.longest <= range.max + 0.2);
    check("a moving camera's shot ends with its movement", s.frozen == 0);
    check("never the same one twice running", s.repeats == 0);
    check("share roughly right", s.share() > 0.10 && s.share() < 0.45);
}

// Only the time really watched counts.
void check_viewer(const RacePath& line) {
    const Style st = style(GAME_OFTEN, GAME_VERY_LONG);
    Player p(line, st);
    Seen s;
    double before = 0;
    for (int k = 0; k < 20 && std::fabs(before) < 1; ++k) p.play(3, s), before = p.owed();
    p.pause(60);
    check("a pause changes nothing", std::fabs(before) >= 1 && std::fabs(p.owed() - before) < 0.2);
    before = p.owed(), p.rewind(1);
    check("rewinding itself changes nothing", std::fabs(p.owed() - before) < 0.2);
    p.play(20, s), p.restart(), p.pause(1);
    check("a restart starts the count again", p.owed() == 0);
    s = Seen();
    for (int k = 0; k < 6; ++k) p.play(17, s), p.pause(30), p.play(9, s), p.rewind(1);
    std::printf("with pauses and rewinds: %.1f%% of the time (50%% wanted)\n", 100 * s.share());
    check("share roughly right with pauses and rewinds", s.share() > 0.25 && s.share() < 0.75);
}

// The settings changed during a replay: they hold from the next shot.
void check_changes(const RacePath& line) {
    Style st = style(GAME_NEVER, GAME_SHORT);
    Player p(line, st);
    auto next_shot = [&p] { for (Seen s; s.shots == 0 && !p.ended();) p.play(STEP * 1.5, s); };
    Seen never, unticked, only, longer;
    p.play(30, never);
    check("Never: none", never.game == 0);
    st = style(GAME_MOSTLY, GAME_SHORT), st.game_cams.clear();
    p.play(30, unticked);
    check("nothing ticked: none", unticked.game == 0);
    st = style(GAME_RARELY, GAME_SHORT);
    st.mix.roadside = st.mix.low = st.mix.high = st.mix.long_lens = st.mix.handheld = 0;
    next_shot(), p.play(30, only);
    check("every other shot type at Never: game cameras only", only.share() == 1);
    st = style(GAME_MOSTLY, GAME_SHORT);
    p.play(10, only);
    const double owed = p.owed();
    st = style(GAME_MOSTLY, GAME_VERY_LONG);
    p.pause(1);
    check("a new length keeps the count", std::fabs(p.owed() - owed) < 0.2);
    next_shot();
    while (!p.ended()) p.play(10, longer);
    check("a new length from the next shot", longer.longest > 0 && longer.shortest >= 11.9);
}
}  // namespace

int main(int argc, char** argv) {
    RacePath line;
    if (argc < 2 || !load_newest(argv[1], line)) { std::printf("usage: share_test <folder with a race line>\n"); return 2; }
    std::printf("%s, %.0f m\n", line.name().c_str(), line.length());
    for (int length = 0; length < GAME_LENGTHS; ++length) check_length(line, length);
    check_viewer(line);
    check_changes(line);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
