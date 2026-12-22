// Offline check that the director keeps hold of the replay camera (no game
// needed): director_test.exe <empty folder for a test race line>
// Starts a copy of itself as a stand-in game holding one camera and a
// replay clock where the real game has them, then breaks things on purpose.
#include "../src/activity.h"
#include "../src/camfile.h"
#include "../src/camlayout.h"
#include "../src/director.h"
#include "../src/gameaddr.h"
#include "../src/pathstore.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>

namespace {
const uint64_t CAM_BLOCK = 0x200000000, CAM = CAM_BLOCK + 0x100, FOV_OBJ = CAM_BLOCK + 0x800;
const uint64_t CLOCK_OBJ = CAM_BLOCK + 0x1000, CLOCK = CLOCK_OBJ + 0x338;   // offsets: gameclock.cpp
const uint64_t KEYS = CAM_BLOCK + 0x1800, LIST = CAM_BLOCK + 0x2000, ELEMENT = 0x780, SHAKE = CAM_BLOCK + 0x5200;   // offsets: camswitch.cpp
// Places in the list; the game's cameras are at 0 and 2.
const int OPENING_AT = 1, OTHER_AT = 3, MARKER_AT = 4;
// Two blocks of memory side by side, which a search reads one after the other.
const uint64_t BLOCK_1 = 0x210010000, BLOCK_2 = BLOCK_1 + 0x10000;
// Memory shared with the graphics card, and a second camera object.
const uint64_t GPU_BLOCK = 0x220000000, CAM_2 = BLOCK_1 + 0x100;
const uint64_t BIG_BLOCK = 0x180000000, BIG = 160u << 20;   // takes a search in parts a while
// The trail to the cameras (camtrail.h): the owner, and two replay cameras whose live positions are CAM and CAM_2.
const uint64_t OWNER = CAM_BLOCK + 0x6000, REPLAY_CAM = CAM - gameaddr::LIVE_POSITION, REPLAY_CAM_2 = CAM_2 - gameaddr::LIVE_POSITION;
const double START = 100.0;   // game clock at race time 0
const double SPEED = 30.0, RACE_SECS = 100.0;

int stand_in_game() {
    const uint64_t base = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr)), ptr = base + gameaddr::CLOCK_ROOT;
    bool ok = VirtualAlloc(reinterpret_cast<void*>(CAM_BLOCK - 0x10000), 0x18000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) &&
              VirtualAlloc(reinterpret_cast<void*>(ptr), 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) &&
              VirtualAlloc(reinterpret_cast<void*>(base + gameaddr::CAMERA_ROOT), 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) &&
              VirtualAlloc(reinterpret_cast<void*>(BIG_BLOCK), BIG, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) &&
              VirtualAlloc(reinterpret_cast<void*>(GPU_BLOCK), 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE | PAGE_WRITECOMBINE) &&
              VirtualAlloc(reinterpret_cast<void*>(BLOCK_1 - 0x10000), 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) &&
              VirtualAlloc(reinterpret_cast<void*>(BLOCK_2), 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!ok) return 1;
    *reinterpret_cast<uint64_t*>(ptr) = CLOCK_OBJ;
    *reinterpret_cast<uint64_t*>(CAM_BLOCK) = ptr;   // tells the test it is ready
    Sleep(120000);
    return 0;
}

// Two game cameras: one on the car, placed by its size, and one moving past it, in metres.
std::vector<GameCam> test_cams() {
    GameCam still, moving;
    still.slot = 7, still.by_size = true, still.times = {0}, still.keys = {CamPose{{0.5, 1.25, -2}, 10, 5, 0, 45}};
    moving.slot = 14, moving.times = {0, 10};
    moving.keys = {CamPose{{5, 1, 8}, 0, 0, 0, 30}, CamPose{{5, 1, -8}, 0, 0, 0, 30}};
    return {still, moving};
}

// Cars: width, top and front as the game would have them; the rest as the mod estimates it.
CarBox car_box(double half_width, double top, double front) {
    CarBox b;
    const Vec3 key = slot_opening(0);
    box_from_opening(key + Vec3{half_width - 1, top - 1, front - 1}, key, b);
    return b;
}
const CarBox CAR_1 = car_box(1.1, 1.25, 1.4), CAR_2 = car_box(1.16, 1.64, 2.51);

struct Rig {
    CarBox car = CAR_1;      // the car in the replay
    std::vector<GameCam> cams = test_cams();
    GameProcess g;
    Settings set;
    std::string log;                       // messages to the player
    std::unique_ptr<Activity> activity;    // these and the details, as roadside.exe writes them
    double now = 1000, race = 0;
    bool driving = false;   // what Data Out says (all zeros in a replay)
    uint64_t clock_ptr = 0;
    std::unique_ptr<Director> d;
    std::unique_ptr<NewestLine> lines;   // the test's race lines; looked at by run()
    bool settle = true;   // let searches end between steps (they take real time, `now` is made up)
    int searches = 0;     // for a camera, started by run() so far (counted with `settle` only)

    void new_director() {
        d = std::make_unique<Director>(g, set, cams, [this] { return lines->line(); },
                                       [this](const char* m) { log += std::string(m) + "\n", activity->say(m); },
                                       [this](const char* m) { activity->detail(m); });
    }

    void place(const Vec3& p) {   // as the game does on a cut: position and view matrix
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, float(-p.x), float(-p.y), float(-p.z), 1};
        g.put(CAM, p);
        g.write(CAM + 0x168, m, sizeof m);
    }
    void camera_ok(bool ok) { g.put(CAM - 0x18, ok ? FOV_OBJ : uint64_t(0)); }
    // The trail to the camera at CAM; without it (as in most tests here) cameras are searched for.
    void trail_ok(bool ok) { g.put(g.base() + gameaddr::CAMERA_ROOT, ok ? OWNER : uint64_t(0)); }
    void trail_class(bool ok) { g.put(REPLAY_CAM, ok ? g.base() + gameaddr::REPLAY_CAMERA_CLASS : g.base() + 0x1000); }
    void trail_to(uint64_t replay_cam, uint64_t second = 0) {
        g.put(OWNER + gameaddr::REPLAY_CAMERA, replay_cam), g.put(OWNER + gameaddr::REPLAY_CAMERA_2, second);
    }
    void make_trail() {
        g.put(OWNER, g.base() + gameaddr::CAMERA_ROOT_CLASS), trail_class(true);
        g.put(REPLAY_CAM_2, g.base() + gameaddr::REPLAY_CAMERA_CLASS), trail_to(REPLAY_CAM), trail_ok(true);
    }
    void shake_in_list(int at, int slot, bool ok) {
        const uint64_t rec = LIST + at * ELEMENT + camlayout::SHAKE;
        const float shake[7] = {SHAKE_FREQ1, 0.5f, SHAKE_FREQ2, 0.18f, SHAKE_PITCH, 0.97f, ok ? shake_tag(slot) : 0.0f};
        g.write(rec, shake, sizeof shake), g.put(rec - 0x104, uint8_t(ok));
    }
    // The second camera object, as after a restart.
    void camera_2_ok(bool ok) {
        const float view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        g.write(CAM_2 + 0x168, view, sizeof view), g.put(CAM_2 - 0x18, ok ? FOV_OBJ : uint64_t(0));
        if (!ok) g.put(CAM_2 - 0x20, uint64_t(0));
    }
    void choose_2(int at, const Vec3& p) {
        uint64_t e = LIST + at * ELEMENT;
        g.put(CAM_2 - 0x20, e), g.put(CAM_2 + 0x1a8, e + 0x150), g.put(CAM_2 + 0x500, int32_t(at)), g.put(CAM_2, p);
    }
    void pick_2() { choose_2(OPENING_AT, fit_position(slot_opening(0), car)); }
    bool moved_2() { Vec3 p; g.get(CAM_2, p); return norm(p) > 50; }   // to a roadside spot
    // Searches started while this long goes by.
    int count(double secs, bool playing = true) { const int before = searches; run(secs, playing); return searches - before; }
    void clock_ok(bool ok) { g.put(clock_ptr, ok ? CLOCK_OBJ : uint64_t(0)); }
    uint64_t shown() { uint64_t e = 0; g.get(CAM - 0x20, e); return e; }
    void choose(int at, const Vec3& p) {   // as the game does when the player picks a camera
        uint64_t e = LIST + at * ELEMENT;
        g.put(CAM - 0x20, e), g.put(CAM + 0x1a8, e + 0x150), g.put(CAM + 0x500, int32_t(at));
        place(p);
    }
    // Picks one of the mod's types; the game fits its position to the car.
    void pick(int at, int slot) { choose(at, fit_position(slot_opening(slot), car)); }
    Vec3 still_pos() const { return fit_position(cams[0].keys[0].pos, car); }
    // Watches the replay for a while: which game cameras show? `right`: the
    // one placed by the car's size only ever stood where it belongs.
    void watch(bool& still, bool& moving, bool& right) {
        still = moving = false, right = true;
        for (int k = 0; k < 400; ++k) {
            run(0.2);
            if (shown() == LIST) still = true, right = right && norm(pos() - still_pos()) < 1e-6;
            moving = moving || shown() == LIST + 2 * ELEMENT;
            if (race > RACE_SECS - 10) race = 2;
        }
    }
    void make_list() {
        const CamPose keys[] = {cams[0].keys[0], CamPose{slot_opening(0)}, cams[1].keys[0], CamPose{slot_opening(3)},
                                CamPose{slot_marker(0)}, CamPose{slot_marker(3)}};
        for (int k = 0; k < 6; ++k) {
            const CamPose& p = keys[k];
            float raw[9] = {float(p.pos.x), float(p.pos.y), float(p.pos.z), 1, float(p.yaw), float(p.pitch), float(p.roll), 1, float(p.fov)};
            g.write(KEYS + k * 0x100, raw, sizeof raw);
            g.put(LIST + k * ELEMENT + 0x20, KEYS + k * 0x100);
        }
    }
    Vec3 pos() { Vec3 p; g.get(CAM, p); return p; }
    void run(double secs, bool playing = true) {
        lines->refresh();
        for (int n = int(std::lround(secs / 0.02)); n > 0; --n) {
            now += 0.02;
            if (playing) race += 0.02;
            g.put(CLOCK, float(START + race));
            d->telemetry(driving, driving);
            d->step(now);
            searches += settle && d->searching();
            while (settle && d->searching()) Sleep(1);
        }
    }
    // Seconds until the director finds the camera (`most`: not found).
    double wait_for_camera(double most) {
        const double from = now;
        while (now - from < most && !said("camera found")) run(0.02);
        return now - from;
    }
    bool said(const char* s) const { return log.find(s) != std::string::npos; }
    // Does the camera still move on to new spots?
    bool following() { Vec3 a = pos(); run(15); return norm(pos() - a) > 1.0; }
};

int failed = 0;
void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}
void skip(const char* what, const char* why) { std::printf("skip  %s (%s)\n", what, why); }

bool under_wine() { return GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") != nullptr; }

// The log file must be enough to tell what happened (details, activity.h).
void check_log(Rig& r, const std::string& dir) {
    WIN32_FIND_DATAA fd;
    const std::string logs = dir + "\\logs\\";
    HANDLE h = FindFirstFileA((logs + "*.log").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    // What `act` adds to the log file.
    auto told = [&](const std::function<void()>& act) {
        auto text = [&] {
            r.activity->flush();
            std::ifstream f(logs + fd.cFileName, std::ios::binary);
            std::stringstream s;
            s << f.rdbuf();
            return s.str();
        };
        const size_t before = text().size();
        act();
        return text().substr(before);
    };
    auto has = [](const std::string& text, std::initializer_list<const char*> all) {
        for (const char* s : all)
            if (text.find(s) == std::string::npos) return std::printf("      missing: %s\n", s), false;
        return true;
    };
    r.camera_ok(false), r.race = RACE_SECS + 500, r.new_director(), r.run(2);
    std::string t = told([&] { r.race = 1, r.run(30); });
    check("log: a replay opens, no camera: every search, its reason and result, and the end of them",
          has(t, {"can be showing, clock 101.", "camera search starts (a replay can be showing, try 1 of 6)", "try 6 of 6",
                  "camera search done after", "new cameras: 0", "searches given up after 6"}));
    t = told([&] { r.camera_ok(true), r.pick(OPENING_AT, 0), r.race = 5, r.run(40); });
    check("log: a pick: camera, type, address, shots", has(t, {"found a camera at 0x200000100, shows our slot 1",
          "camera now in use: \"", "(slot 1), at 0x200000100 (by a search), clock 1", "shot 1: ", "race time ", "zoom"}));
    t = told([&] { r.run(5, false), r.run(1), r.race = 1, r.run(5); });
    check("log: pause, play and Restart, with the clock",
          has(t, {"clock stopped at 14", "clock started at 14", "clock jumped back from 14", " to 101.0", "(clock stopped, try 1 of 3)",
                  "(clock jumped back, try 1 of 3)", "one is in use"}));
    t = told([&] { r.choose(0, {1, 2, 3}), r.run(2); });
    check("log: camera let go, and why", has(t, {"not one of the mod's camera types now", "camera let go: \""}));
    t = told([&] { r.run(300, false); });
    check("log: nothing written while nothing happens", std::count(t.begin(), t.end(), '\n') < 20);
    t = told([&] {
        r.settle = false, r.run(0.1), r.run(1.2, false);
        for (int k = 0; k < 1000 && !r.d->searching(); ++k) r.run(0.02);
        r.race = RACE_SECS + 500, r.run(0.06);
        r.settle = true, r.run(1);
    });
    check("log: the replay ends during a search: cancelled",
          has(t, {"can be showing any more (clock outside that race)", "camera search cancelled after"}));
    t = told([&] {
        r.race = 5, r.camera_ok(true), r.set.cams.slot[0] = "Roadside Random";
        r.new_director(), r.pick(OPENING_AT, 0);
        for (int k = 0; k < 400; ++k) r.run(0.2), r.race = r.race > RACE_SECS - 10 ? 2 : r.race;
    });
    check("log: the search for shake records", has(t, {"shake search 1 starts for slot 1 (none known yet)", "shake search for slot 1 done", "records found: 2"}));
}

// How often the memory is searched, and that picks are noticed all the same.
// "A few": what one event may bring (searchpace.h).
void check_searches(Rig& r) {
    const int few = SearchPace::TRIES_KNOWN, all = SearchPace::TRIES;
    const Vec3 game_cam = r.cams[0].keys[0].pos;
    auto follow = [&] { r.new_director(), r.race = 20, r.pick(OPENING_AT, 0), r.run(5); };
    follow();
    check("following: no search while the replay plays", r.count(20) == 0);
    check("long pause: a few searches, then none", r.count(30, false) == few && r.count(120, false) == 0);
    check("...it plays on: a few, then none", r.count(20) == few && r.count(20) == 0);
    r.run(3, false), r.camera_2_ok(true), r.choose_2(0, game_cam), r.run(60, false);
    r.pick_2(), r.run(0.2);
    check("long pause, another camera made in it, a mod type picked and played: noticed at once", r.moved_2());
    r.camera_2_ok(false);

    follow(), r.race = RACE_SECS - 0.5;
    check("replay over, clock standing at its end: no search", r.count(120, false) == 0);
    follow(), r.race = RACE_SECS + 500;
    check("another race's replay while following: no search", r.count(60) == 0 && r.count(60, false) == 0);
    follow(), r.camera_ok(false);
    check("left to the menus, clock standing within the race: no search in the end",
          r.count(60, false) <= 2 * all && r.count(120, false) == 0);
    r.camera_ok(true), r.race = 2, r.pick(OPENING_AT, 0), r.log.clear();
    check("...the replay opened again: found at once", r.wait_for_camera(20) < 0.1);

    r.new_director(), r.race = 5, r.choose(0, game_cam);
    r.run(20);
    check("the game's own camera in use throughout: no search after the first few", r.count(60) == 0);
    r.log.clear(), r.pick(OPENING_AT, 0);
    check("...then a mod type: found at once", r.wait_for_camera(20) < 0.1);

    // A second replay with a camera object of its own; the first one's stays readable.
    r.choose(0, game_cam), r.run(20), r.race = RACE_SECS + 500, r.run(20);
    r.camera_2_ok(true), r.pick_2(), r.race = 1, r.run(0.2);
    check("second replay opens on a mod type, with a new camera: found at once", r.moved_2());
    r.camera_2_ok(false);

    // No event tells of this camera.
    r.camera_ok(false), r.new_director(), r.race = 5, r.run(60), r.race = 5;
    r.camera_ok(true), r.pick(OPENING_AT, 0), r.log.clear();
    check("camera missed by the first searches: found within half a minute while it plays",
          r.wait_for_camera(60) < SearchPace::SPARE_GAP + 0.1);
    r.camera_ok(false), r.new_director(), r.race = 5, r.run(60, false);
    check("...but in a pause no search goes on", r.count(120, false) == 0);
    r.camera_ok(true);
}

// The trail to the live cameras (camtrail.h): used instead of any search, and
// the searches when it fails.
void check_trail(Rig& r) {
    const Vec3 game_cam = r.cams[0].keys[0].pos;
    std::string details;
    auto director = [&] {
        details.clear(), r.log.clear();
        r.d = std::make_unique<Director>(r.g, r.set, r.cams, [&r] { return r.lines->line(); },
                                         [&r](const char* m) { r.log += std::string(m) + "\n"; },
                                         [&details](const char* m) { details += std::string(m) + "\n"; });
    };
    auto times = [&](const char* s) {
        int n = 0;
        for (size_t at = 0; (at = details.find(s, at)) != std::string::npos; ++at) ++n;
        return n;
    };
    const std::string way = r.set.cams.slot[0];
    r.set.cams.slot[0] = "Roadside Random";
    r.camera_2_ok(false), r.choose(0, game_cam), r.make_trail();

    // The game has just started: the camera is there but has shown nothing yet.
    r.g.put(CAM - 0x20, uint64_t(0)), r.camera_ok(false);
    director(), r.race = RACE_SECS + 500;
    check("trail good, no replay: nothing announced, no search", r.count(5) == 0 && !r.said("located") && details.find("trail") == std::string::npos);
    r.race = 5;
    check("...replay opens, no pick yet: no search, ready", r.count(60) == 0 && r.said("located") && !r.said("camera found"));
    r.race = 5, r.camera_ok(true), r.pick(OPENING_AT, 0);
    check("...first pick: found at once", r.wait_for_camera(20) < 0.05 && times("(by the trail)") == 1);
    r.run(0.1, false);
    check("...and the shot is there", r.shown() == LIST + MARKER_AT * ELEMENT && !is_near_car(r.pos()));
    check("...follows; pause and Restart: no search", r.count(10) + r.count(20, false) + r.count(5) == 0 && (r.race = 5, r.count(20) == 0) && r.following());

    r.choose(0, game_cam), r.run(2), r.log.clear(), r.pick(OPENING_AT, 0);
    check("game camera, then a mod type again: found at once, no search", r.wait_for_camera(20) < 0.05 && times("camera search") == 0);

    // The replay is left with one of our cameras still on it.
    r.race = 5, r.run(1), r.race = RACE_SECS + 500, r.run(1);
    const Vec3 left = r.pos();
    r.run(60);
    check("another replay or driving on, our camera left in the game: not moved", norm(r.pos() - left) < 1e-9);
    director(), r.pick(OPENING_AT, 0), r.run(5);
    check("mod opened with a camera of ours left over, no replay to follow: not taken for a pick", !r.said("camera found"));
    r.race = 5;

    // The game's list isn't complete yet when the pick is seen.
    uint64_t keys = 0;
    const uint64_t marker_keys = LIST + MARKER_AT * ELEMENT + 0x20;
    r.g.get(marker_keys, keys), r.g.put(marker_keys, uint64_t(0));
    director(), r.pick(OPENING_AT, 0), r.run(0.3);
    const bool waits = r.shown() == LIST + OPENING_AT * ELEMENT && !r.said("are missing");
    r.g.put(marker_keys, keys), r.run(0.3);
    check("pick seen before the game has loaded its list: waited for", waits && r.shown() == LIST + MARKER_AT * ELEMENT && !r.said("are missing"));

    // Another camera object.
    r.run(2), r.camera_2_ok(true), r.pick_2(), r.trail_to(REPLAY_CAM_2), r.run(0.1);
    check("trail leads to a new camera: followed at once, no search", r.moved_2() && times("camera search") == 0);
    r.camera_2_ok(false), r.trail_to(REPLAY_CAM, REPLAY_CAM_2), r.choose(0, game_cam), r.run(2);
    r.camera_2_ok(true), r.pick_2(), r.run(0.1);
    check("the trail's second camera in use: found too", r.moved_2() && times("camera search") == 0);
    r.camera_2_ok(false), r.trail_to(REPLAY_CAM);

    // It fails.
    for (int empty = 0; empty < 2; ++empty) {
        if (empty) r.trail_ok(false);
        else r.trail_class(false);
        r.choose(0, game_cam), director(), r.race = 5;
        check(empty ? "trail empty: searches as before" : "trail leads to something else: searches as before", r.count(30) == SearchPace::TRIES_KNOWN);
        r.pick(OPENING_AT, 0), r.run(0.1), r.race = 5, r.run(20);
        check("...the pick is found and followed; said once in the log",
              r.said("camera found") && times("CAMERA TRAIL FAILS") == 1 && times("(by a search)") == 1);
        r.race = RACE_SECS + 500, r.run(30), r.trail_ok(true), r.trail_class(true), r.race = 5;
        check("...works again: no more searches, told", r.count(30) == 0 && times("camera trail works") == 1);
    }
    r.trail_ok(false), director(), r.race = RACE_SECS + 500, r.run(60);
    check("trail empty without a replay (the game starts): nothing said, no search", details.find("TRAIL") == std::string::npos && !r.d->searching());

    r.trail_ok(true), r.race = 5, r.pick(OPENING_AT, 0), r.run(5);
    r.trail_ok(false);
    const int brief = r.count(0.5, false);
    r.trail_ok(true);
    check("trail unreadable for a moment while following: no search", brief + r.count(5) == 0 && times("FAILS") == 0);
    r.trail_ok(false);
    check("...for longer: searches", r.count(30) > 0 && times("FAILS") == 1);
    r.settle = false, r.run(2.5, false);
    for (int k = 0; k < 2000 && !r.d->searching(); ++k) r.run(0.02);
    const bool was = r.d->searching();
    r.trail_ok(true), r.run(0.04), r.settle = true, r.run(1);
    check("trail back during a search: the search is dropped", was && times("camera search cancelled") >= 1);

    // Shake records.
    auto until_shake = [&](const char* line) {
        for (int k = 0; k < 1000 && !times(line); ++k) r.run(0.2), r.race = r.race > RACE_SECS - 10 ? 2 : r.race;
        return times(line);
    };
    r.shake_in_list(OPENING_AT, 0, true), r.shake_in_list(MARKER_AT, 0, true);
    director(), r.race = 5, r.pick(OPENING_AT, 0);
    check("shake records in the camera list: no search", until_shake("in the camera list") == 1 && times("shake search") == 0);
    bool on = false, off = false;
    for (int k = 0; k < 600; ++k) {
        uint8_t a = 9, b = 9;
        r.run(0.2), r.race = r.race > RACE_SECS - 10 ? 2 : r.race;
        r.g.get(LIST + OPENING_AT * ELEMENT - 0x10, a), r.g.get(LIST + MARKER_AT * ELEMENT - 0x10, b);
        on = on || (a == 1 && b == 1), off = off || (a == 0 && b == 0);
    }
    check("...switched on and off there", on && off);
    r.shake_in_list(MARKER_AT, 0, false);
    director(), r.race = 5, r.pick(OPENING_AT, 0);
    check("one of them isn't there: searched for", until_shake("shake search for slot 1 done") == 1 && times("SHAKE RECORDS NOT IN") == 1);
    r.shake_in_list(OPENING_AT, 0, false);

    r.set.cams.slot[0] = way;
    r.trail_ok(false);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: director_test <empty folder>\n"); return 2; }
    if (std::string(argv[1]) == "game") return stand_in_game();
    std::string dir = argv[1];
    CreateDirectoryA(dir.c_str(), nullptr);
    {
        std::ofstream f(dir + "\\race-20260101-000000-00.path");
        f << "# clock " << START << "\n";
        for (double t = 0; t <= RACE_SECS; t += 0.1) f << 0 << " " << 100 << " " << t * SPEED << " " << t << "\n";
    }
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string cmd = "\"" + std::string(exe) + "\" game";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(exe, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return 2;

    Rig r;
    r.lines = std::make_unique<NewestLine>(dir);
    r.activity = std::make_unique<Activity>(dir + "\\logs", "==== director_test ====");
    r.g.open(pi.dwProcessId);
    for (int k = 0; k < 100 && !r.clock_ptr; ++k) Sleep(50), r.g.get(CAM_BLOCK, r.clock_ptr);
    if (!r.clock_ptr) { std::printf("stand-in game did not start\n"); TerminateProcess(pi.hProcess, 0); return 2; }
    r.camera_ok(true);
    r.g.put(FOV_OBJ + 0x30, 1.0f);
    r.make_list();
    r.choose(0, r.cams[0].keys[0].pos);   // the replay opens on one of the game's own cameras
    r.new_director();

    r.race = 40;
    r.run(3, false);
    check("a game camera shows: left alone", norm(r.pos() - r.cams[0].keys[0].pos) < 1e-6 && r.said("waiting") && r.said("located"));
    r.pick(OPENING_AT, 0);
    r.run(0.08, false);   // the car's size is read first
    check("...on the marker camera", r.shown() == LIST + MARKER_AT * ELEMENT);
    double to_car = norm(r.pos() - Vec3{0, 100, 40 * SPEED});
    check("mod's type picked while paused: shot of the car at once", to_car > 5 && to_car < 50);
    r.run(10);
    check("finds the camera and follows the race", r.said("following your race line") && r.following());
    r.log.clear();
    r.clock_ok(false), r.run(0.02), r.clock_ok(true);
    check("one failed clock read: keeps following", r.following() && r.log.empty());
    r.log.clear();
    r.camera_ok(false), r.run(0.02), r.camera_ok(true);
    check("one failed camera read: keeps following", r.following() && r.log.empty());
    r.log.clear();
    r.camera_ok(false), r.run(1), r.camera_ok(true);
    bool let_go = r.said("camera object unreadable");
    check("long camera failure: lets go, then carries on", let_go && r.following() && r.said("carrying on"));

    r.log.clear();
    Vec3 other{50, 120, 500};
    r.choose(0, other);
    float fov = 0;
    r.g.put(FOV_OBJ + 0x30, 1.25f);
    r.run(5);
    r.g.get(FOV_OBJ + 0x30, fov);
    check("another camera type chosen: never touched", norm(r.pos() - other) < 1e-9 && fov == 1.25f && r.said("waiting"));
    r.race = 5;
    r.pick(OPENING_AT, 0), r.run(0.08, false);
    to_car = norm(r.pos() - Vec3{0, 100, 5 * SPEED});
    check("mod's type picked again: shot of the car at once", to_car > 5 && to_car < 50);
    r.run(5);
    check("...and follows", r.following());
    r.pick(OTHER_AT, 3), r.run(0.1, false);
    check("another of the mod's types picked: seen at once",
          r.shown() == LIST + (MARKER_AT + 1) * ELEMENT && !is_near_car(r.pos()) && r.said("slot 4"));
    r.pick(OPENING_AT, 0), r.run(0.1, false);
    r.pick(OPENING_AT, 0), r.run(0.06, false);
    check("the game resets the camera: shot put back at once",
          r.shown() == LIST + MARKER_AT * ELEMENT && !is_near_car(r.pos()));
    r.place(slot_opening(0)), r.run(0.02, false);
    check("...also when it places its camera after our switch", !is_near_car(r.pos()));

    r.race = RACE_SECS + 500;   // another race's replay
    r.pick(OPENING_AT, 0);
    Vec3 opening = r.pos();
    r.run(3);
    check("not the latest race: the view of the car stays", r.shown() == LIST + OPENING_AT * ELEMENT && norm(r.pos() - opening) < 1e-9);
    r.race = 5, r.run(0.1);

    r.log.clear();
    r.race = RACE_SECS - 1;
    r.run(15);
    r.race = 5;
    check("replay ran past the race and was rewound: follows", r.following() && !r.said("waiting"));

    // Game cameras in the mix.
    CameraType t = builtin_types().front();
    t.name = "With game cameras", t.builtin = t.needs_game_cams = false, t.game_level = GAME_OFTEN;
    t.game_ticks = {};
    t.game_ticks[7] = t.game_ticks[14] = true;
    r.set.cams.custom = {t}, r.set.cams.slot[0] = t.name;
    r.log.clear(), r.race = 2;
    const uint64_t marker = LIST + MARKER_AT * ELEMENT;
    bool still = false, moved = false, road = false, mixed_up = false, turned = false;
    for (int k = 0; k < 400; ++k) {
        Vec3 a = r.pos();
        uint64_t e = r.shown();
        r.run(0.2);
        if (r.shown() != e) continue;   // cut in between
        if (e == LIST) still = still || norm(r.pos() - r.still_pos()) < 1e-6;
        else if (e == LIST + 2 * ELEMENT) moved = moved || (r.pos().z < a.z && r.pos().x == 5);
        else if (e == marker) {
            float rot[3] = {9, 9, 9};
            r.g.read(FOV_OBJ + 0x20, rot, sizeof rot);
            road = true, turned = turned || rot[0] || rot[1] || rot[2];
            mixed_up = mixed_up || r.pos().y < 50;   // a car-relative position left on the marker camera
        }
        if (r.race > RACE_SECS - 10) r.race = 2;
    }
    check("mixes still and moving game cameras with roadside shots", still && moved && road && r.log.empty());
    check("roadside shots after a game camera: right place and aim", !mixed_up && !turned);

    for (int k = 0; k < 500 && r.shown() == marker; ++k) {
        r.run(0.2);
        if (r.race > RACE_SECS - 10) r.race = 2;
    }
    check("(a game camera is on screen)", r.shown() != marker);
    r.pick(OPENING_AT, 0), r.run(0.1);
    check("game resets the camera during a game camera shot: carries on", r.shown() != LIST + OPENING_AT * ELEMENT);
    for (int k = 0; k < 500 && r.shown() == marker; ++k) {
        r.run(0.2);
        if (r.race > RACE_SECS - 10) r.race = 2;
    }
    r.log.clear();
    r.choose(r.shown() == LIST ? 2 : 0, {1, 2, 3});
    r.run(8);
    check("player picks a game camera meanwhile: never touched", norm(r.pos() - Vec3{1, 2, 3}) < 1e-9 && r.said("waiting"));

    {   // The car's size, read from the opening camera.
        const std::string file = dir + "\\race-20260101-000000-00.path";
        auto save_line = [&](int car) {
            std::ofstream f(file);
            f << "# clock " << START << "\n";
            if (car) f << "# car " << car << "\n";
            for (double t = 0; t <= RACE_SECS; t += 0.1) f << 0 << " " << 100 << " " << t * SPEED << " " << t << "\n";
        };
        // Opens a replay on the mod's type (after a menu, which has no camera).
        auto open_replay = [&](int car, const Vec3& opening) {
            r.camera_ok(false), r.run(1), save_line(car);
            r.camera_ok(true), r.race = 5, r.choose(OPENING_AT, opening), r.run(0.2);
        };
        bool still, moving, right;
        r.new_director();
        const Vec3 car_1 = fit_position(slot_opening(0), CAR_1);
        open_replay(11, car_1), r.watch(still, moving, right);
        check("replay opens on a mod type: game cameras fitted to the car", still && moving && right);
        open_replay(11, car_1), r.watch(still, moving, right);
        check("...the same car again: fitted too", still && right);

        r.car = CAR_2;   // but the game still shows its opening camera for the last car
        r.log.clear(), open_replay(22, car_1), r.watch(still, moving, right);
        check("another car, camera left over from the last: cameras that need the size left out",
              !still && moving && !r.said("can't be shown"));
        r.choose(0, r.still_pos()), r.run(2), r.pick(OPENING_AT, 0), r.run(0.2), r.watch(still, moving, right);
        check("...after a pick they are back, fitted to this car", still && moving && right);

        // The camera is found while its position is still the last camera's.
        r.choose(0, r.still_pos()), r.run(2), r.car = CAR_1;
        r.choose(OPENING_AT, {-1.2, 1.1, 3.0}), r.run(0.04);
        const bool waited = r.shown() == LIST + OPENING_AT * ELEMENT;
        r.pick(OPENING_AT, 0), r.run(0.06);
        const bool cut = r.shown() != LIST + OPENING_AT * ELEMENT;
        r.watch(still, moving, right);
        check("position arrives late after a pick: waited for, then the right size", waited && cut && still && right);

        r.choose(0, r.still_pos()), r.run(2), r.choose(OPENING_AT, {-1.2, 1.1, 3.0}), r.run(0.2);
        const bool gave_up = r.shown() != LIST + OPENING_AT * ELEMENT;
        r.log.clear(), r.watch(still, moving, right);
        check("position never fits a car: shots go on without those cameras",
              gave_up && !still && moving && !r.said("can't be shown"));
        r.choose(0, {1, 2, 3}), r.run(1), save_line(0);
    }

    r.race = 5;
    r.choose(MARKER_AT, slot_marker(0)), r.run(0.06, false);
    check("camera file of an older install (menu shows the marker): works", norm(r.pos() - slot_marker(0)) > 100);
    // Fresh start with a mod type showing, and shake records in the game.
    for (int s = 0; s < 2; ++s) {
        const float shake[7] = {SHAKE_FREQ1, 0.5f, SHAKE_FREQ2, 0.18f, SHAKE_PITCH, 0.97f, shake_tag(0)};
        r.g.write(SHAKE + s * 0x400, shake, sizeof shake), r.g.put(SHAKE + s * 0x400 - 0x104, uint8_t(1));
    }
    r.set.cams.slot[0] = builtin_types().front().name;
    r.new_director();
    r.log.clear(), r.pick(OPENING_AT, 0), r.run(0.04, false);
    check("replay opens on a mod type: found by the first search", r.said("camera found"));
    r.run(0.06, false);
    check("...and the shot is there a few steps later", r.shown() == LIST + MARKER_AT * ELEMENT);
    bool shook = false, steady = false;
    int wide = 0, zooming = 0;   // of the 0.2 s pieces
    for (int k = 0; k < 600; ++k) {
        float fov_a = 0, fov_b = 0;
        r.g.get(FOV_OBJ + 0x30, fov_a);
        r.run(0.2);
        r.g.get(FOV_OBJ + 0x30, fov_b);
        wide += fov_a == fov_b && std::fabs(fov_b - WIDE_FOV * 3.14159265 / 180) < 1e-4, zooming += fov_a != fov_b;
        uint8_t a = 9, b = 9;
        r.g.get(SHAKE - 0x108, a), r.g.get(SHAKE + 0x400 - 0x108, b);
        shook = shook || (a == 1 && b == 1), steady = steady || (a == 0 && b == 0);
        if (r.race > RACE_SECS - 10) r.race = 2;
    }
    check("some shots stay on the wide angle, others zoom", wide > 100 && zooming > 50);
    check("handheld shots switch the shake on, others off", shook && steady && !r.said("no shake"));
    auto shaking = [&] { uint8_t on = 9; r.g.get(SHAKE - 0x108, on); return on == 1; };
    auto wait_for_shake = [&] {
        for (int k = 0; k < 1000 && !shaking(); ++k) {
            r.run(0.2);
            if (r.race > RACE_SECS - 10) r.race = 2;
        }
        return shaking();
    };
    const bool shaken = wait_for_shake();
    r.choose(0, r.cams[0].keys[0].pos), r.run(1);
    const bool reset = !shaking();
    r.race = 2, r.pick(OPENING_AT, 0), r.run(1);
    check("camera let go during a handheld shot: shake off; on again after another pick", shaken && reset && wait_for_shake());

    // A race, then replays, each with a camera that no search has seen yet.
    auto race_first = [&] {
        r.new_director();
        r.camera_ok(false), r.race = 0, r.driving = true, r.run(90);
        r.log.clear(), r.camera_ok(true), r.race = 5;
    };
    race_first(), r.driving = false, r.pick(OPENING_AT, 0);
    check("replay opens on a mod type after a race: found at once", r.wait_for_camera(60) < 0.1);
    race_first(), r.driving = false, r.choose(0, r.cams[0].keys[0].pos), r.run(60);
    r.pick(OPENING_AT, 0);
    check("a mod type picked a minute into a replay: found at once", r.wait_for_camera(60) < 0.1);
    race_first(), r.pick(OPENING_AT, 0);
    check("driving data still coming in: no search", r.wait_for_camera(20) > 19);
    r.race = 2, r.driving = false;
    check("...a search once it ends", r.wait_for_camera(20) < 0.1);
    race_first(), r.driving = false, r.race = 90, r.pick(OPENING_AT, 0);
    for (int k = 0; k < 100; ++k) r.race -= 0.25, r.run(0.02, false);   // 25 s back
    r.run(5, false);
    check("race paused and rewound: no search", !r.said("camera found") && !r.d->searching());
    race_first(), r.driving = false, r.race = RACE_SECS - 0.5, r.pick(OPENING_AT, 0), r.run(20, false);
    check("clock standing at the end of the race (menus): no search", !r.said("camera found"));
    r.race = RACE_SECS + 500, r.run(20);
    check("a replay of another race: no search", !r.said("camera found"));
    r.race = 5;
    check("...the latest race's replay opens: found at once", r.wait_for_camera(20) < 0.1);
    {   // The race line is only there after the mod has started.
        const std::string file = dir + "\\race-20260101-000000-00.path", away = dir + "\\away";
        MoveFileA(file.c_str(), away.c_str());
        race_first(), r.driving = false, r.pick(OPENING_AT, 0), r.run(10, false);
        check("no race line: no search, and says why", !r.said("camera found") && r.said("no race line saved"));
        r.driving = true, r.run(3), MoveFileA(away.c_str(), file.c_str()), r.race = 2, r.driving = false;
        check("...a race driven since: found at once", r.wait_for_camera(20) < 0.1);
    }

    {   // Reading in parts finds the same as reading in one go.
        const double tag = 1234.5678;
        r.g.put(SHAKE + 0x900, tag);
        auto count = [&](uint64_t part) {
            MemScanner scan(r.g);
            int n = 0;
            auto f = [&](uint64_t a, const double* v, size_t c) {
                for (size_t i = 0; i < c; ++i) n += v[i] == tag && a + i * 8 == SHAKE + 0x900;
                return true;
            };
            while (scan.next(part, f, 0)) {}
            return n;
        };
        check("memory read in parts: nothing missed or read twice", count(4096) == 1 && count(MemScanner::NO_LIMIT) == 1);
    }

    {   // A shake record that starts in one block, with its tag in the next.
        const uint64_t rec = BLOCK_2 - 8;
        const float shake[7] = {SHAKE_FREQ1, 0.5f, SHAKE_FREQ2, 0.18f, SHAKE_PITCH, 0.97f, shake_tag(2)};
        r.g.write(rec, shake, 8), r.g.write(BLOCK_2, shake + 2, 20), r.g.put(rec - 0x104, uint8_t(1));
        Shake s(r.g);
        while (!s.search(2)) Sleep(1);
        s.set(true, 1, 1);
        uint8_t on = 0;
        r.g.get(rec - 0x108, on);
        check("shake record across two blocks of memory: found", s.slot() == 2 && on == 1);
        r.g.put(BLOCK_2 + 16, 0.0f), s.set(false, 0, 0);   // the game uses the place for something else
        r.g.get(rec - 0x108, on);
        check("shake record gone from its place: not written", on == 1);
        r.g.put(BLOCK_2 + 16, shake_tag(2));

        // Slot 2 again, as after another pick: search() can only be true at
        // once without a new search.
        s.let_go();
        const bool let_go = s.slot() == -1;
        check("shake records found before: used again without a search", let_go && s.search(2) && s.slot() == 2);
        s.set(true, 1, 1), r.g.get(rec - 0x108, on);
        const bool set_again = on == 1;
        s.set(false, 0, 0), r.g.get(rec - 0x108, on);
        check("...and written again", set_again && on == 0);
        while (!s.search(0)) Sleep(1);
        check("...also after another slot was searched for", s.slot() == 0 && s.search(2) && s.slot() == 2);
        r.g.put(BLOCK_2 + 16, 0.0f);   // moved elsewhere by the game
        const uint64_t moved = BLOCK_1 + 0x4000;
        r.g.write(moved, shake, sizeof shake), r.g.put(moved - 0x104, uint8_t(1));
        s.let_go();
        const bool stale = !s.search(2);
        while (!s.search(2)) Sleep(1);
        s.set(true, 1, 1), r.g.get(moved - 0x108, on);
        check("shake record gone since: searched for and found again", stale && s.slot() == 2 && on == 1);
        r.g.put(moved + 24, 0.0f), r.g.put(BLOCK_2 + 16, shake_tag(2));

        Shake other(r.g);   // another slot wanted halfway, then the camera lost, then ours again
        other.search(0), Sleep(3), other.search(2), other.let_go();
        const bool dropped = other.slot() == -1;
        while (!other.search(2)) Sleep(1);
        check("shake search given up and started again: finds the last slot wanted", dropped && other.slot() == 2);
        const DWORD from = GetTickCount();
        for (int k = 0; k < 20; ++k) { Shake quit(r.g); quit.search(2), Sleep(1); }   // ends with its thread at work
        check("closing during a shake search: ends at once", GetTickCount() - from < 1000);
    }

    {
        bool read = false;
        MemScanner(r.g).next(MemScanner::NO_LIMIT, [&](uint64_t a, const double*, size_t) {
            read = read || (a >= GPU_BLOCK && a < GPU_BLOCK + 0x10000);
            return true;
        });
        const char* gpu = "graphics card memory (very slow to read): left out of searches";
        if (under_wine()) skip(gpu, "Wine doesn't report which memory is write-combined");
        else check(gpu, !read);
        const double nan = std::nan("");
        check("NaN is not one of our markers", slot_of_marker({nan, nan, nan}) < 0 &&
              slot_of_marker({slot_marker(0).x, slot_marker(0).y, nan}) < 0 && slot_of_marker(slot_marker(3)) == 3);
    }

    // Restart makes a new camera object and the replay plays on at once; the
    // old object stays in memory. Picked before (0) or after (1) the search.
    for (int late = 0; late < 2; ++late) {
        r.new_director();
        r.race = 40, r.pick(OPENING_AT, 0), r.run(5);
        r.camera_2_ok(true);
        if (late) r.choose_2(0, r.cams[0].keys[0].pos);
        else r.pick_2();
        r.race = 1, r.run(1);
        if (late) r.pick_2(), r.run(0.1);
        check(late ? "...also if the pick comes later" : "Restart with a new camera, playing on at once: followed", r.moved_2());
        r.camera_2_ok(false);
    }

    check_trail(r);
    check_searches(r);
    check_log(r, dir);

    {   // The first shot after a pick, while the shake records are looked for.
        r.new_director();
        r.set.cams.slot[0] = "Roadside Random";
        r.race = 40, r.pick(OPENING_AT, 0), r.run(0.02, false);
        LARGE_INTEGER per_s, a, b;
        QueryPerformanceFrequency(&per_s);
        double longest = 0;
        int late = 0, steps = 0;
        r.settle = false;
        for (const DWORD from = GetTickCount(); GetTickCount() - from < 1500; ++steps) {
            QueryPerformanceCounter(&a), r.run(0.02), QueryPerformanceCounter(&b);
            const double ms = 1000 * double(b.QuadPart - a.QuadPart) / double(per_s.QuadPart);
            longest = std::max(longest, ms), late += ms > 4;
            Sleep(1);
        }
        r.settle = true;
        std::printf("      %d steps, %d over 4 ms, longest %.1f ms\n", steps, late, longest);
        check("first shot: the search for shake records doesn't hold it up", late <= 2);
    }

    // The zoom while a search for a new camera runs: started by a pause (0) or
    // by a Restart (1).
    for (int restart = 0; restart < 2; ++restart) {
        r.new_director();
        r.set.cams.slot[0] = "Roadside Random";   // no game cameras
        const double fov_min = r.set.style.fov_min;
        r.set.style.fov_min = 0.1;   // the zoom moves however far the car is
        r.race = 40, r.pick(OPENING_AT, 0), r.run(5);
        r.settle = false;
        if (restart) r.race = 5, r.run(0.02);
        else r.run(2.02, false);
        LARGE_INTEGER per_s, a, b;
        QueryPerformanceFrequency(&per_s);
        double longest = 0;
        int steps = 0, during = 0, late = 0;
        for (; steps < 2000 && (r.d->searching() || steps < 8); ++steps) {
            during += r.d->searching();
            QueryPerformanceCounter(&a), r.run(0.02), QueryPerformanceCounter(&b);
            const double ms = 1000 * double(b.QuadPart - a.QuadPart) / double(per_s.QuadPart);
            longest = std::max(longest, ms), late += ms > 4;
            Sleep(1);
        }
        r.settle = true;
        std::printf("      %d steps during the search, %d over 4 ms, longest %.1f ms\n", during, late, longest);
        check(restart ? "Restart: the search for a new camera doesn't hold up the shot"
                      : "Play pressed during a search: the shot isn't held up", during > 0 && late <= 2);
        r.set.style.fov_min = fov_min;
    }

    r.g.put(LIST + MARKER_AT * ELEMENT + 0x20, uint64_t(0));
    r.choose(0, {1, 2, 3}), r.run(1);
    r.pick(OPENING_AT, 0), opening = r.pos(), r.run(2);
    check("no marker camera in the game: nothing written", norm(r.pos() - opening) < 1e-9 && r.said("are missing"));

    // The camera file: the menu shows the opening camera, the rest is spare.
    std::string err, game = "<Cams NumCams=\"2\">\r\n<Cam Group=\"5\"></Cam>\r\n<Cam Group=\"6\"></Cam>\r\n</Cams>";
    SlotFlags ours{};
    ours[0] = true;
    auto file = build_cams(game, ours, err);
    auto el = cam_elements(file);
    check("camera file: opening camera in the slot, marker and replaced camera spare",
          el.size() == 4 && el[0].group == 5 && el[0].text.find("BoundingBoxSpace") != std::string::npos && el[1].group == 6 &&
              el[2].group == SPARE_GROUP && el[3].group == SPARE_GROUP && el[3].text.find("WorldSpace") != std::string::npos &&
              has_roadside_cams(file) && xml_attr(file, "NumCams") == "4");

    TerminateProcess(pi.hProcess, 0);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    if (failed) std::printf("last log:\n%s", r.log.c_str());
    return failed ? 1 : 0;
}
