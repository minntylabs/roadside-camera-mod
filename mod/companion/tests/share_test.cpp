// Offline check of the game cameras' share of the viewing time
// (gamebalance.h), no game needed: share_test.exe <folder with a race line>
// Plays the race line as replays, 20 steps a second, for each "Include game
// cameras" level with 1, 8 and 15 game cameras ticked and with short,
// normal and long other shots; then pauses, rewinds, restarts and changes
// the setting. What was shown is added up here, apart from the mod's count.
#include "../src/camtype.h"
#include "../src/pathstore.h"
#include "../src/spots.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

namespace {
const double STEP = 0.05;
const int REPLAYS = 200;
int failed = 0;

void check(const char* what, bool ok) {
    if (!ok) std::printf("FAIL  %s\n", what), ++failed;
}

// What the viewer saw.
struct Seen {
    double game = 0, other = 0;           // s
    int shots = 0, repeats = 0;           // repeats: the same game camera twice running
    double shortest = 1e9, longest = 0;   // game camera shots that ran to their end (s)
    std::map<std::string, int> cams;
    std::map<int, int> game_runs, other_runs;   // how many runs of 1, 2, 3... shots of one kind
    double share() const { return game + other > 0 ? game / (game + other) : 0; }
    static int longest_run(const std::map<int, int>& r) { return r.empty() ? 0 : r.rbegin()->first; }
};

class Player {
public:
    Player(const RacePath& line, const Style& st) : spots_(line, st), line_(line) {
        double prog;
        Vec3 p;
        while (!line.at_time(first_, prog, p)) first_ += STEP;
        for (last_ = first_; line.at_time(last_ + STEP, prog, p);) last_ += STEP;
        t_ = first_;
    }
    double length() const { return last_ - first_; }
    bool ended() const { return t_ >= last_; }
    void restart() { t_ = first_, end_run(), have_ = false, last_cam_.clear(); }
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
    void count_runs(Seen& s) { runs_ = &s; }
    double owed() const { return spots_.planner().balance().owed(); }

private:
    void end_run() {
        if (run_ && runs_) ++(run_game_ ? runs_->game_runs : runs_->other_runs)[run_];
        run_ = 0;
    }
    void step(double dt, Seen* seen) {
        now_ += STEP, t_ += dt;
        double prog;
        Vec3 car;
        Shot next;
        if (!line_.at_time(t_, prog, car) || !spots_.update(now_, t_, prog, next)) return;
        bool game = next.type == Shot::Game;
        if (seen) {
            if (have_ && shot_.type == Shot::Game && !cut_short_ && shot_.end_s < line_.length()) {   // the finish cuts shots short
                seen->shortest = std::min(seen->shortest, t_ - began_);
                seen->longest = std::max(seen->longest, t_ - began_);
            }
            ++seen->shots;
            if (game) ++seen->cams[next.custom], seen->repeats += next.custom == last_cam_;
        }
        if (game) last_cam_ = next.custom;
        if (run_ && game != run_game_) end_run();
        run_game_ = game, ++run_;
        shot_ = next, have_ = true, cut_short_ = false, began_ = t_;
    }
    PathSpots spots_;
    const RacePath& line_;
    double first_ = 0, last_ = 0, t_ = 0, now_ = 1000, began_ = 0;
    Shot shot_;
    bool have_ = false, cut_short_ = false, run_game_ = false;
    int run_ = 0;
    std::string last_cam_;
    Seen* runs_ = nullptr;
};

// Other shots of about 3 s, the built-in ones, or 20 s.
enum Others { Short3, Normal, Long20, OTHERS };
const char* OTHER_NAMES[OTHERS] = {"3 s", "normal", "20 s"};

Style style(int level, int cams, Others others) {
    Style st;
    st.game_share = GAME_SHARE[level];
    for (int k = 0; k < cams; ++k) st.game_cams.push_back({slot_game_name(k), {{2 * k, 0}, {2 * k + 1, 0}}});
    if (others != Normal) {
        st.mix.roadside = st.mix.low = st.mix.high = st.mix.long_lens = st.mix.handheld = 0;
        CustomShot c;
        c.secs = others == Short3 ? 3 : 20;
        c.name = "A", st.customs.push_back({c, 3});
        c.name = "B", st.customs.push_back({c, 3});
    }
    return st;
}

double percentile(std::vector<double> v, double p) {
    std::sort(v.begin(), v.end());
    return v[size_t(p * (v.size() - 1))];
}

void measure(const RacePath& line, int level, int cams, Others others) {
    const char* LEVELS[GAME_LEVELS] = {"Never", "Rarely", "Sometimes", "Often", "Mostly"};
    Style st = style(level, cams, others);
    Player player(line, st);
    Seen all;
    player.count_runs(all);
    std::vector<double> shares;
    for (int n = 0; n < REPLAYS; ++n) {
        double game = all.game, other = all.other;
        player.restart();
        while (!player.ended()) player.play(10, all);
        shares.push_back((all.game - game) / (all.game - game + all.other - other));
    }
    player.restart();
    std::printf("%-9s %2d ticked, others %-6s: %5.1f%% of the time; one replay: %3.0f-%3.0f%% (8 in 10), %3.0f-%3.0f%% (all)",
                LEVELS[level], cams, OTHER_NAMES[others], 100 * all.share(), 100 * percentile(shares, 0.1),
                100 * percentile(shares, 0.9), 100 * percentile(shares, 0), 100 * percentile(shares, 1));
    std::printf("; longest run: %d game, %d other\n", Seen::longest_run(all.game_runs), Seen::longest_run(all.other_runs));
    if (level == GAME_NEVER) return check("Never: none", all.game == 0);
    check("share of the time", std::fabs(all.share() - GAME_SHARE[level]) < 0.03);
    check("3-5 s long", all.shortest >= 2.9 && all.longest <= 5.2);
    check("never the same one twice running", cams == 1 || all.repeats == 0);
    double least = 1, most = 0, total = 0;
    for (const auto& c : all.cams) total += c.second;
    for (const auto& c : all.cams) least = std::min(least, c.second / total), most = std::max(most, c.second / total);
    check("all shown, equally likely", int(all.cams.size()) == cams && most - least < 0.05);
    check("random order: runs of different lengths", all.game_runs.size() > 1 && all.other_runs.size() > 1);
}

void check_viewer(const RacePath& line) {
    // Pauses and rewinds: the time really watched keeps the share.
    for (int level : {GAME_RARELY, GAME_SOMETIMES, GAME_OFTEN, GAME_MOSTLY}) {
        Style st = style(level, 8, Normal);
        Player p(line, st);
        Seen s;
        for (int n = 0; n < REPLAYS; ++n) {
            p.restart();
            for (int k = 0; k < 6; ++k) p.play(17, s), p.pause(30), p.play(9, s), p.rewind(3);
        }
        std::printf("with pauses and rewinds, %2.0f%% wanted: %.1f%%\n", 100 * GAME_SHARE[level], 100 * s.share());
        check("share with pauses and rewinds", std::fabs(s.share() - GAME_SHARE[level]) < 0.03);
    }
    Style st = style(GAME_OFTEN, 8, Long20);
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

    // The setting changed halfway: the next minute has the new share, with
    // no making up for the minute before.
    for (auto change : {std::make_pair(GAME_RARELY, GAME_MOSTLY), std::make_pair(GAME_MOSTLY, GAME_RARELY)}) {
        Seen after;
        for (int n = 0; n < REPLAYS; ++n) {
            Seen skip;
            st = style(change.first, 8, Normal);
            p.restart(), p.play(60, skip);
            st = style(change.second, 8, Normal);
            p.play(8, skip), p.play(60, after);
        }
        std::printf("changed %2.0f%% -> %2.0f%%: next minute %.1f%%\n", 100 * GAME_SHARE[change.first],
                    100 * GAME_SHARE[change.second], 100 * after.share());
        check("share after a change", std::fabs(after.share() - GAME_SHARE[change.second]) < 0.05);
    }
    // Game cameras ticked only after a while: no burst of them.
    Seen after;
    for (int n = 0; n < REPLAYS; ++n) {
        Seen skip;
        st = style(GAME_OFTEN, 0, Normal);
        p.restart(), p.play(60, skip);
        st = style(GAME_OFTEN, 8, Normal);
        p.play(8, skip), p.play(60, after);
    }
    std::printf("ticked after a minute, 50%% wanted: next minute %.1f%%\n", 100 * after.share());
    check("ticked late: no burst", std::fabs(after.share() - 0.5) < 0.05);
}

double share_of(const RacePath& line, const Style& st) {
    Player p(line, st);
    Seen s;
    while (!p.ended()) p.play(10, s);
    return s.share();
}
}  // namespace

int main(int argc, char** argv) {
    RacePath line;
    if (argc < 2 || !load_newest(argv[1], line)) { std::printf("usage: share_test <folder with a race line>\n"); return 2; }
    std::printf("%s, %.0f m, %d replays each\n", line.name().c_str(), line.length(), REPLAYS);
    for (int level = 0; level < GAME_LEVELS; ++level)
        for (int others = 0; others < OTHERS; ++others)
            for (int cams : {1, 8, 15}) measure(line, level, cams, Others(others));
    check_viewer(line);

    check("nothing ticked: no game cameras", share_of(line, style(GAME_MOSTLY, 0, Normal)) == 0);
    Style st = style(GAME_RARELY, 2, Normal);
    st.mix.roadside = st.mix.low = st.mix.high = st.mix.long_lens = st.mix.handheld = 0;
    Player p(line, st);
    Seen opening, s;
    p.play(15, opening);   // always a roadside shot
    p.play(p.length() - 25, s);   // nothing fits in the last metres: a roadside shot, as before
    check("every other shot type at Never: game cameras only, after the opening shot", s.share() == 1);

    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
