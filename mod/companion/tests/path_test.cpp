// Offline check of race-line recording and spots (no game needed):
//   path_test.exe record <paths dir> <samples.txt>
//       Feeds telemetry samples ("racing ms x y z clock position
//       [game_clock]" per line, e.g. columns of a tools/autopilot/racelog.py
//       log) through PathRecorder, then lists the saved lines.
//   path_test.exe check <empty folder>
//       Feeds made-up races and replays through PathRecorder and checks
//       which lines are saved.
//   path_test.exe spots <paths dir>
//       Plays a simulated replay of the newest saved line by race time
//       (as the replay clock gives it) through PathSpots; prints the
//       shot list (type, where, how far ahead, height) and a summary.
//   path_test.exe spots <paths dir> "<camera type>"
//       The same with one of the built-in camera types (camtype.h);
//       "all": each built-in type in turn; "handheld": the first one with
//       handheld shots added; "custom": a test type made of custom shot
//       types only. Default: the first one.
//   path_test.exe spots <paths dir> "<camera type>" <cameras.ini>
//       Any camera type (built-in or the player's own, with their custom
//       shot types) from a cameras.ini.
#include <winsock2.h>
#include "../src/pathstore.h"
#include "../src/racelines.h"
#include "../src/camtype.h"
#include "../src/slotconfig.h"
#include "../src/spots.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

namespace {
int record(const std::string& dir, const char* samples) {
    std::ifstream in(samples);
    if (!in) { std::printf("cannot read %s\n", samples); return 1; }
    CreateDirectoryA(dir.c_str(), nullptr);
    {
        PathRecorder rec([](const char* m) { std::printf("recorder: %s\n", m); });
        rec.open(dir, 0);   // any free port: only add() is used
        std::string line;
        int n = 0;
        while (std::getline(in, line)) {
            std::istringstream s(line);
            int racing, pos;
            unsigned ms;
            Vec3 p;
            float clock;
            if (!(s >> racing >> ms >> p.x >> p.y >> p.z >> clock >> pos)) continue;
            rec.add(racing != 0, ms, p, clock, pos);
            float game;
            if (s >> game) rec.add_game_clock(game);
            ++n;
        }
        std::printf("%d samples fed\n", n);
    }   // closes the open line
    for (const RacePath& p : load_paths(dir)) std::printf("saved %s: %.0f m\n", p.name().c_str(), p.length());
    return 0;
}

int failed = 0;

void check(const std::string& what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failed;
}

// A made-up drive round a circular lap: off the grid, then a steady speed
// that swings a little. Another `pace` is another drive of the same road.
struct Drive {
    double top = 50, pace = 0, secs = 155;   // m/s, m/s, race time at the end
    double at(double t) const {              // metres driven
        double grid = top / 10;              // seconds to reach top speed
        double s = t < grid ? 5 * t * t : top * (t - grid / 2);
        return s + pace * std::max(t - 5, 0.0) + 10 * (1 - std::cos(t / 9));
    }
    Vec3 place(double t) const {
        double a = at(t) / RADIUS;
        return {RADIUS * std::cos(a), 100, RADIUS * std::sin(a)};
    }
    double lap_time(double laps) const {
        double t = 0;
        while (at(t) < laps * LAP) t += 0.01;
        return t;
    }
    static constexpr double RADIUS = 400, LAP = 2 * 3.14159265358979 * RADIUS;
};

// A recorder with its own folder of lines, and telemetry to feed it.
class Track {
public:
    explicit Track(const std::string& dir) : dir_(dir) {
        CreateDirectoryA(dir.c_str(), nullptr);
        WIN32_FIND_DATAA fd;   // lines of an earlier run
        HANDLE h = FindFirstFileA((dir + "\\race-*.path").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do DeleteFileA((dir + "\\" + fd.cFileName).c_str()); while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        rec_.open(dir, 0);
    }
    // Drives (or replays) from race time `from` to `to`, 60 samples a second.
    // `game_clock`: game clock minus race time; 0: the clock can't be read.
    void play(const Drive& d, double from, double to, double game_clock = 1000) {
        for (double t = from; t <= to; t += 1.0 / 60) {
            sample(d.place(t), t);
            if (game_clock > 0) rec_.add_game_clock(float(game_clock + t));
        }
    }
    void sample(const Vec3& p, double t) { rec_.add(true, ms_ += 17, p, float(t), 1, car); }
    int car = 0;   // the car's number in the telemetry; 0: not known
    void pause() { rec_.add(false, ms_ += 17, {}, 0, 0); }
    void lose(double secs) { ms_ += unsigned(secs * 1000); }   // no telemetry arrives
    void leave() { rec_.add(true, ms_ += 17, {5000, 0, 5000}, 0, 0); }   // back to free roam
    void race(const Drive& d, double game_clock = 1000) { play(d, 0, d.secs, game_clock), leave(); }

    std::vector<RacePath> lines() const { return load_paths(dir_); }   // newest first
    size_t count() const { return lines().size(); }
    bool told(const char* s) const { return details_.find(s) != std::string::npos; }   // for the log file
    std::string newest() const { auto l = lines(); return l.empty() ? "" : l[0].name(); }
    // Is the newest line the whole of this drive, usable in its replay?
    bool newest_is(const Drive& d, double game_clock = 1000) const {
        RacePath l;
        return load_newest(dir_, l) && holds(l, d, 0, d.secs) && std::fabs(l.clock_offset() - game_clock) < 0.01;
    }
    static bool holds(const RacePath& l, const Drive& d, double from, double to) {
        double prog, last = -1;
        Vec3 p;
        if (!l.timed() || l.at_time(from - 2.5, prog, p) || l.at_time(to + 2.5, prog, p)) return false;
        for (double t = from + 0.5; t < to - 0.5; t += 0.37) {
            if (!l.at_time(t, prog, p) || norm(p - d.place(t)) > 2 || prog < last) return false;
            last = prog;
        }
        return true;
    }

private:
    std::string dir_;
    std::string details_;
    PathRecorder rec_{[](const char*) {}, [this](const char* m) { details_ += std::string(m) + "\n"; }};
    unsigned ms_ = 5000;
};

void check_car(const std::string& dir) {
    const Drive race;
    Track t(dir + "\\car");
    t.car = 3456, t.race(race);
    check("car number saved with the race line", t.count() == 1 && t.newest_is(race) && t.lines()[0].car() == 3456);
    Drive other;
    other.pace = 3;
    t.car = 0, t.race(other);
    check("car number not known: the line is saved without one", t.count() == 2 && t.newest_is(other) && t.lines()[0].car() == 0);
}

void check_replays(const std::string& dir) {
    const Drive race;   // three laps
    const double lap = race.lap_time(1);
    struct Part { const char* what; double from, to; } parts[] = {
        {"0.6 laps", 0, 0.6 * lap},
        {"1.3 laps", 0, race.lap_time(1.3)},
        {"all but the last 5 s", 0, race.secs - 5},
        {"0.5 laps from the middle", lap, race.lap_time(1.5)},
        {"1.5 laps from the middle", lap, race.lap_time(2.5)},
        {"the last 1.3 laps", race.lap_time(1.7), race.secs},
    };
    for (const Part& w : parts) {
        Track t(dir + "\\part");
        t.race(race);
        const std::string saved = t.newest();
        double from = w.from + 0.05;   // sampled at other moments than the race
        t.play(race, from, (from + w.to) / 2), t.pause();
        bool paused = t.count() == 1 && t.newest() == saved;
        t.play(race, (from + w.to) / 2, w.to), t.pause();
        paused = paused && t.count() == 1 && t.newest() == saved;
        t.leave();
        check(std::string("replay, ") + w.what + ": not saved at a pause", paused);
        check(std::string("replay, ") + w.what + ": the full line stays", t.count() == 1 && t.newest_is(race));
    }
    {
        Track t(dir + "\\restarted");
        t.race(race);
        t.play(race, 0, race.lap_time(1.3)), t.play(race, 0, race.lap_time(1.6)), t.play(race, 0, 20);
        for (double at = 60; at > 45; at -= 0.1) t.sample(race.place(at), at);   // Rewind held
        t.play(race, 45, 100), t.leave();
        check("replay restarted and rewound: the full line stays", t.count() == 1 && t.newest_is(race));
    }
    {
        Track t(dir + "\\full");
        t.race(race);
        for (int k = 1; k <= 5; ++k) t.play(race, 0.03 * k, race.secs - 0.02 * k, k == 2 ? 0 : 1000 + k), t.pause(), t.leave();
        check("full replay, five times: one full line, clock offset from the race", t.count() == 1 && t.newest_is(race));
        Drive other = race;
        other.pace = 1;
        t.race(other);
        t.play(race, 0, 60), t.leave();
        check("older race's replay, part: the latest race stays the newest", t.count() == 2 && t.newest_is(other));
        t.play(race, 0, race.secs), t.leave();
        check("older race's replay, all of it: becomes the newest", t.count() == 2 && t.newest_is(race));
    }
    {
        Track t(dir + "\\noclock");
        t.race(race, 0);
        t.play(race, 0, 80), t.leave();
        check("line without clock offset: a partial replay isn't saved", t.count() == 1);
        t.play(race, 0, race.secs), t.leave();
        check("line without clock offset: a full replay supplies it", t.count() == 1 && t.newest_is(race));
    }
    {
        Drive fast;
        fast.top = 120, fast.secs = 100;
        Track t(dir + "\\fast");
        t.race(fast);
        t.play(fast, 0.05, 70), t.pause(), t.leave();
        check("replay at 430 km/h: the full line stays", t.count() == 1 && t.newest_is(fast));
    }
    {
        Drive sprint;
        sprint.secs = 25;
        Track t(dir + "\\sprint");
        t.play(sprint, 0, sprint.secs), t.pause();   // straight from the finish to the replay
        t.play(sprint, 0, 10), t.pause(), t.leave();
        check("replay of a race under 30 s: the full line stays", t.count() == 1 && t.newest_is(sprint));
    }
    {
        Track t(dir + "\\rewound");
        Drive undone = race;
        undone.pace = 2;
        t.play(race, 0, 60), t.play(undone, 60, 80), t.pause();
        t.play(race, 60, race.secs), t.leave();
        check("race with a rewind: one line, times in order", t.count() == 1 && t.newest_is(race));
        t.play(race, 0, 100), t.leave();
        check("...and its replay isn't saved", t.count() == 1 && t.newest_is(race) && t.told("part of a drive already saved"));
    }
    {
        Track t(dir + "\\told");
        t.play(race, 0, 80), t.pause(), t.play(race, 60, race.secs), t.leave();
        check("the log tells of the rewind and of what was saved", t.count() == 1 && t.told("cut back from race time 80.00 to 60.00") &&
              t.told("race line written: race time 0.00 to") && t.told("with the game clock"));
    }
}

void check_new_races(const std::string& dir) {
    const Drive old;
    struct New { const char* what; double pace, secs; } races[] = {
        {"fewer laps", 0.7, old.lap_time(2)},
        {"the same laps, a little faster", 0.3, old.secs},
        {"the same laps, slower", -1, old.secs + 3},
        {"given up after 1.3 laps", -0.7, old.lap_time(1.3)},
        {"given up after 0.6 laps", 0.7, old.lap_time(0.6)},
    };
    for (const New& n : races) {
        Drive d = old;
        d.pace = n.pace, d.secs = n.secs;
        Track t(dir + "\\new");
        t.race(old);
        t.play(d, 0, 4), t.pause();
        bool grid = t.count() == 1 && t.newest_is(old);
        t.play(d, 4, d.secs), t.pause();
        bool paused = t.count() == 2 && t.newest_is(d);
        t.leave();
        check(std::string("new race, ") + n.what + ": nothing to save yet in step off the grid", grid);
        check(std::string("new race, ") + n.what + ": saved and the newest at a pause", paused);
        check(std::string("new race, ") + n.what + ": saved, the longer line stays",
              t.count() == 2 && t.newest_is(d) && Track::holds(t.lines()[1], old, 0, old.secs));
    }
    {
        Drive again = old;
        again.pace = 0.5;
        Track t(dir + "\\restart");
        t.play(old, 0, 20, 1000), t.pause(), t.play(again, 0, again.secs, 1030), t.leave();
        check("race restarted after 20 s: the new attempt is the newest, with its own clock offset", t.newest_is(again, 1030));
    }
    {
        Track t(dir + "\\untimed");
        {
            std::ofstream f(dir + "\\untimed\\race-20200101-000000-00.path");   // from an older version
            for (double s = 0; s < old.secs; s += 0.1) { Vec3 p = old.place(s); f << p.x << " " << p.y << " " << p.z << "\n"; }
        }
        Drive d = old;
        d.secs = old.lap_time(1.3);
        t.race(d);
        check("line without race times: a new race is saved, the longer line stays", t.count() == 2 && t.newest_is(d));
    }
}

void check_lost_data(const std::string& dir) {
    const Drive race;
    const Vec3 podium{3000, 100, 0};
    {
        Track t(dir + "\\lost");
        t.play(race, 0, 60), t.lose(12), t.play(race, 72, race.secs), t.leave();
        RacePath l;
        double prog, last = -1;
        Vec3 p;
        bool ok = load_newest(dir + "\\lost", l) && t.count() == 1 && l.timed();
        for (double s = 0.5; ok && s < race.secs - 0.5; s += 0.37) {
            ok = l.at_time(s, prog, p) && prog >= last && (s > 59.5 && s < 72.5 ? true : norm(p - race.place(s)) < 2);
            last = prog;
        }
        check("12 s of telemetry lost: the line goes on after it", ok);
        std::string saved = t.newest();
        t.play(race, 0.05, 100), t.pause(), t.leave();
        check("...and a replay across the gap isn't saved", t.count() == 1 && t.newest() == saved);
    }
    {
        Track t(dir + "\\podium");
        t.play(race, 0, race.secs);
        for (double s = race.secs; s < race.secs + 60; s += 1.0 / 60) t.sample(podium, s);
        t.leave();
        check("moved to the podium for a minute: not in the line", t.count() == 1 && t.newest_is(race));
    }
    {
        Track t(dir + "\\podium");
        t.play(race, 0, race.secs), t.pause();
        for (double s = race.secs + 30; s < race.secs + 60; s += 1.0 / 60) t.sample(podium, s);
        t.leave();
        check("moved to the podium after a pause in the data: not in the line", t.count() == 1 && t.newest_is(race));
    }
    {
        Track t(dir + "\\glitch");
        t.play(race, 0, 60), t.sample(podium, 60.01), t.play(race, 60.02, race.secs), t.leave();
        check("one stray sample: left out, the line goes on", t.count() == 1 && t.newest_is(race));
    }
}

// The zooms of the built-in camera types: their shares, and that nothing
// else about a shot depends on them.
void check_zoom(const std::string& dir) {
    Drive d;
    d.secs = 1500;
    Track track(dir + "\\zoom");
    track.race(d);
    const RacePath line = track.lines().at(0);
    Style varied, before;
    varied.mix = before.mix = builtin_types()[1].mix, varied.vary_zoom = true;
    ShotPlanner a(line, varied), b(line, before);
    int n = 0, wide = 0, medium = 0, far_off = 0, far_wide = 0;
    bool same = true, plain = true;
    double prog;
    Vec3 car;
    for (double t = 5; line.at_time(t, prog, car); t += 4) {
        const Shot x = n ? a.next(prog, d.top, t) : a.opening(prog, t), y = n ? b.next(prog, d.top, t) : b.opening(prog, t);
        same = same && x.type == y.type && norm(x.pos - y.pos) == 0 && x.end_s == y.end_s;
        plain = plain && y.zoom == ZOOM_CHANGE && y.fov == 0;
        ++n, wide += x.fov > 0, medium += x.zoom == ZOOM_MEDIUM;
        if (norm(x.pos - car) > 200) ++far_off, far_wide += x.fov > 0;
    }
    std::printf("      %d shots: %d wide, %d medium, %d follow; %d far\n", n, wide, medium, n - wide - medium, far_off);
    check("built-in type: about 40% wide angle, 25% medium zoom", n > 200 && std::abs(wide - 0.40 * n) < 0.05 * n &&
          std::abs(medium - 0.25 * n) < 0.05 * n);
    check("far shots get wide angles too", far_wide > 0);
    check("the zoom changes neither place nor length of a shot", same);
    check("the player's own type: zoom as before", plain);
    int kinds[ZOOM_KINDS] = {};
    for (double t = 5; t < 305; t += 3) {   // picks at different moments
        line.at_time(t, prog, car);
        const Shot x = ShotPlanner(line, varied).opening(prog, t);
        ++kinds[x.fov > 0 ? 2 : x.zoom == ZOOM_MEDIUM ? 1 : 0];
    }
    std::printf("      opening shots: %d follow, %d medium, %d wide\n", kinds[0], kinds[1], kinds[2]);
    check("first shot after a pick: any of the zooms", kinds[0] > 15 && kinds[1] > 10 && kinds[2] > 20);
}

// The recording thread, fed with packets as the game sends them.
void check_thread(const std::string& dir) {
    const int port = 53917;   // not the game's: the mod may be running
    RaceLines lines(dir + "\\thread", [](const char* m) { std::printf("recorder: %s\n", m); });
    lines.start(port);
    const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in to{};
    to.sin_family = AF_INET, to.sin_port = htons(u_short(port)), to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    auto send = [&](bool racing, float clock) {
        unsigned char d[324] = {};
        const int32_t on = racing;
        const uint32_t ms = uint32_t(clock * 1000);
        const float xyz[3] = {0, 100, clock * 30};
        if (racing) std::memcpy(d, &on, 4), std::memcpy(d + 4, &ms, 4), std::memcpy(d + 244, xyz, 12), std::memcpy(d + 308, &clock, 4), d[314] = 1;
        sendto(s, reinterpret_cast<const char*>(d), sizeof d, 0, reinterpret_cast<const sockaddr*>(&to), sizeof to);
    };
    auto until = [](const std::function<bool()>& ok, int ms) {
        for (; ms > 0 && !ok(); ms -= 5) Sleep(5);
        return ok();
    };
    check("thread: no line yet", !lines.newest());
    for (int k = 0; k < 300; ++k) send(true, 1 + k * 0.1f), Sleep(1);
    check("thread: driving is seen", until([&] { return lines.telemetry().racing; }, 1000) && !lines.newest());
    send(false, 0);
    until([&] { return !lines.telemetry().racing; }, 1000);
    const auto first = lines.newest();
    check("thread: a pause is told once its line is there", first && first->length() > 800);
    for (int k = 0; k < 100; ++k) send(true, 25 + k * 0.1f), Sleep(1);
    check("thread: driving on after a rewind", until([&] { return lines.telemetry().racing; }, 1000));
    check("thread: data stops: not driving any more", until([&] { return !lines.telemetry().racing; }, 4000));
    send(false, 0);
    check("thread: the longer line replaces it, the old one stays usable",
          until([&] { return lines.newest() != first; }, 3000) && lines.newest() && lines.newest()->length() > first->length());
    closesocket(s);
}

int check_recorder(const std::string& dir) {
    CreateDirectoryA(dir.c_str(), nullptr);
    check_car(dir);
    check_replays(dir);
    check_new_races(dir);
    check_lost_data(dir);
    check_thread(dir);
    check_zoom(dir);
    if (failed) std::printf("%d FAILED\n", failed);
    else std::printf("all passed\n");
    return failed ? 1 : 0;
}

std::string zoom_text(const Shot& s) {
    char b[32];
    if (s.fov > 0) std::snprintf(b, sizeof b, "wide angle %g", s.fov);
    else if (s.zoom == ZOOM_CHANGE) return "follows";
    else std::snprintf(b, sizeof b, "%g m", s.zoom);
    return b;
}

int spots(const std::string& dir, const CameraType& type, const SlotConfig& cams = SlotConfig{}) {
    RacePath line;
    if (!load_newest(dir, line)) { std::printf("no saved line\n"); return 1; }
    if (!line.timed()) { std::printf("%s has no race times / clock offset\n", line.name().c_str()); return 1; }
    std::printf("camera type \"%s\"\n", type.name.c_str());
    Style st;
    st.mix = type.mix, st.vary_zoom = type.builtin;
    for (const ShotWeight& w : type.shots)
        if (const CustomShot* c = cams.find_shot(w.shot)) st.customs.push_back({*c, w.often});
    PathSpots ps(line, st);
    int jumps = 0, gaps = 0, per_type[Shot::TYPE_COUNT] = {};
    std::map<std::string, int> per_custom;
    double worst = 0, closest = 1e9, t0 = -1, t1 = 0, prog, prev = -1;
    Vec3 car;
    for (double t = -5; t < 1e6; t += 1.0 / 60) {   // replay clock, as race time
        bool on = line.at_time(t, prog, car);
        if (!on) { if (t0 >= 0) break; continue; }
        if (t0 < 0) t0 = t;
        t1 = t;
        if (prev >= 0 && prog < prev - 1e-6) ++gaps;   // progress must not run back
        prev = prog;
        Shot shot;
        if (ps.update(t, t, prog, shot)) {
            ++jumps, ++per_type[shot.type];
            if (shot.type == Shot::Custom) ++per_custom[shot.custom];
            Vec3 on = line.point(shot.spot_s);
            Vec3 flat = shot.pos - on;
            flat.y = 0;
            worst = std::max(worst, norm(flat));
            double secs = 0;   // how long the car takes to reach the shot's end
            for (double u = t, p2; u < t + 120 && line.at_time(u, p2, car) && p2 < shot.end_s; u += 0.05) {
                secs = u - t;
                Vec3 gap = shot.pos - car;
                gap.y = 0;
                if (shot.type != Shot::Game) closest = std::min(closest, norm(gap));
            }
            std::printf("  t %5.1f car %5.0f m: %-14s %-6s at %5.0f m (%4.0f m ahead), %4.1f m off, %+5.1f m up,"
                        " ends %4.0f m past (%4.1f s), zoom %s%s\n",
                        t, prog, shot.name().c_str(), shot.type == Shot::Custom ? "" : length_name(shot.length),
                        shot.spot_s, shot.spot_s - prog, norm(flat), shot.pos.y - on.y, shot.end_s - shot.spot_s, secs,
                        zoom_text(shot).c_str(), shot.shake > 0 ? ", handheld" : "");
        }
    }
    std::printf("%s: clock offset %.3f, race time %.1f..%.1f s, %.0f m; %d jumps, progress ran back %d times;"
                " spot furthest from the line %.1f m, car comes within %.2f m (sideways) of a camera\n", line.name().c_str(), line.clock_offset(), t0, t1,
                line.length(), jumps, gaps, worst, closest);
    for (int k = 0; k < Shot::TYPE_COUNT; ++k) std::printf("  %s: %d", shot_name(k), per_type[k]);
    std::printf("\n");
    for (const auto& c : per_custom) std::printf("  \"%s\": %d", c.first.c_str(), c.second);
    if (!per_custom.empty()) std::printf("\n");
    return 0;
}

// A camera type of custom shot types only (see "custom" in the usage).
SlotConfig custom_test(CameraType& type) {
    SlotConfig c;
    CustomShot s;
    s.name = "Low near the line", s.offset = MIN_OFFSET, s.heights = 1u << 0, s.secs = 5, s.pass = CustomShot::Middle;
    s.where = CustomShot::Straights;
    c.shots.push_back(s);
    s = CustomShot{};
    s.name = "Far high, never", s.side = CustomShot::Left, s.offset = 12, s.heights = (1u << 7) | (1u << 8);
    s.secs = 8, s.pass = CustomShot::Never, s.zoom = ZOOM_TIGHT;
    c.shots.push_back(s);
    s = CustomShot{};
    s.name = "Handheld late", s.side = CustomShot::Right, s.offset = 3, s.heights = (1u << 2) | (1u << 3);
    s.secs = 4, s.pass = CustomShot::Late, s.shake = 0.5, s.where = CustomShot::Bends;
    c.shots.push_back(s);
    type = CameraType{};
    type.name = "custom test";
    type.mix.roadside = type.mix.low = type.mix.high = type.mix.long_lens = 0;
    for (const CustomShot& x : c.shots) type.set_often(x.name, 2);
    return c;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc >= 4 && std::string(argv[1]) == "record") return record(argv[2], argv[3]);
    if (argc >= 3 && std::string(argv[1]) == "check") return check_recorder(argv[2]);
    if (argc >= 3 && std::string(argv[1]) == "spots") {
        std::string want = argc >= 4 ? argv[3] : builtin_types().front().name;
        int code = -1;
        for (const CameraType& t : builtin_types())
            if (want == "all" || want == t.name) code = std::max(code, spots(argv[2], t));
        if (argc >= 5) {   // any type from a cameras.ini
            SlotConfig cams;
            std::string warn;
            if (!cams.load(argv[4], warn)) { std::printf("cannot read %s\n", argv[4]); return 1; }
            std::printf("%s", warn.c_str());
            const CameraType* t = cams.find(want);
            if (!t) { std::printf("no camera type \"%s\"\n", want.c_str()); return 2; }
            return spots(argv[2], *t, cams);
        }
        if (want == "custom") {
            CameraType t;
            SlotConfig cams = custom_test(t);
            return spots(argv[2], t, cams);
        }
        if (want == "handheld") {   // the first built-in type plus handheld shots
            CameraType t = builtin_types().front();
            t.name += " + handheld", t.mix.handheld = 3;
            code = spots(argv[2], t);
        }
        if (code < 0) std::printf("no built-in camera type \"%s\"\n", want.c_str());
        return code < 0 ? 2 : code;
    }
    std::printf("usage: path_test record <dir> <samples.txt> | check <empty folder> | spots <dir> [\"<camera type>\" | all | handheld]\n");
    return 2;
}
