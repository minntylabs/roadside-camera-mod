#include "engine.h"
#include "director.h"
#include "finewait.h"
#include "racelines.h"
#include "slowsteps.h"
#include <memory>

namespace {
// Wall clock (s). Not GetTickCount64(): it moves in steps of 16 ms.
double now_s() {
    LARGE_INTEGER ticks, per_s;
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&per_s);
    return double(ticks.QuadPart) / double(per_s.QuadPart);
}
}  // namespace

Engine::Engine(std::string dir, Activity& log, const Settings& settings, bool debug)
    : dir_(std::move(dir)), log_(log), debug_(debug), shared_(settings) {
    InitializeCriticalSection(&lock_);
}

Engine::~Engine() {
    stop();
    DeleteCriticalSection(&lock_);
}

void Engine::start() {
    if (!thread_) thread_ = CreateThread(nullptr, 0, thread_main, this, 0, nullptr);
}

void Engine::stop() {
    if (!thread_) return;
    InterlockedExchange(&quit_, 1);
    WaitForSingleObject(thread_, 10000);
    CloseHandle(thread_);
    thread_ = nullptr;
}

void Engine::set_settings(const Settings& s) {
    EnterCriticalSection(&lock_);
    shared_ = s;
    changed_ = true;
    LeaveCriticalSection(&lock_);
}

bool Engine::take_settings(Settings& into) {
    EnterCriticalSection(&lock_);
    bool c = changed_;
    if (c) into = shared_, changed_ = false;
    LeaveCriticalSection(&lock_);
    return c;
}

DWORD WINAPI Engine::thread_main(LPVOID self) {
    static_cast<Engine*>(self)->run();
    return 0;
}

void Engine::run() {
    // `set` is read by the director (by reference) and only changed here,
    // between its steps.
    Settings set;
    auto say = [this](const char* m) { log_.say(m); };
    auto detail = [this](const char* m) { log_.detail(m); };
    RaceLines lines(dir_ + "\\paths", say, detail);
    lines.start();
    auto idle = [&](int ms) {
        for (double end = now_s() + ms / 1000.0; !quitting() && now_s() < end;) Sleep(50);
    };
    GameProcess g;
    auto wait_for_game = [&] {
        lines.set_game(0);
        while (!quitting() && !g.open()) idle(2000);
        if (quitting()) return false;
        log_.sayf("game found (pid %lu)", g.pid());
        lines.set_game(g.pid());
        return true;
    };
    log_.say("waiting for Forza Horizon 6...");
    if (!wait_for_game()) return;

    const std::vector<GameCam> cams = load_game_cams(dir_ + "\\GameCameras.xml");
    if (cams.empty()) log_.say("GameCameras.xml is missing: no game cameras in the shot mix");
    take_settings(set);
    auto make = [&] { return std::make_unique<Director>(g, set, cams, [&lines] { return lines.newest(); }, say, detail); };
    auto d = make();
    double next_debug = 0;
    FineWait wait;
    SlowSteps slow(detail);
    double due = 0;                     // when the next step should start (0: no matter)
    while (!quitting()) {
        if (!g.alive()) {
            log_.say("game closed: waiting for it to start again");
            if (!wait_for_game()) break;
            d = make();                     // all addresses are new
            due = 0;
            continue;
        }
        take_settings(set);
        const PathRecorder::Packet k = lines.telemetry();
        if (debug_ && now_s() >= next_debug) {
            next_debug = now_s() + 1.0;
            log_.sayf("debug: data racing %d pos %d car %d clock %.2f at %.1f %.1f %.1f | %s", k.racing, k.position,
                      k.car, k.clock, k.p.x, k.p.y, k.p.z, d->debug().c_str());
        }
        d->telemetry(k.racing, k.position != 0);
        const double start = now_s();
        const int ms = d->step(start);
        const double end = now_s();
        slow.step(end, end - start, due > 0 ? start - due : 0);
        due = end + ms / 1000.0;
        if (ms > 0) wait.ms(ms);
    }
}
