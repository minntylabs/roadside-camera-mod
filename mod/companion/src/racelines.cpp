#include "racelines.h"
#include "gameclock.h"

namespace {
const int WAIT_MS = 50;              // wait for a packet at most this long
const DWORD STOPPED_MS = 2000;       // no packet for this long: Data Out has stopped
const DWORD CHECK_MS = 1000;         // look for a newer file this often, but not while racing
}  // namespace

RaceLines::RaceLines(std::string dir, Say say, Say detail)
    : dir_(std::move(dir)), say_(std::move(say)), detail_(std::move(detail)), rec_(say_, detail_), disk_(dir_) {}

RaceLines::~RaceLines() {
    quit_ = true;
    if (thread_) WaitForSingleObject(thread_, INFINITE), CloseHandle(thread_);
}

void RaceLines::start(int port) {
    if (thread_) return;
    if (!rec_.open(dir_, port)) say_(("UDP port " + std::to_string(port) + " is busy: race lines are not recorded").c_str());
    refresh_newest();
    thread_ = CreateThread(nullptr, 0, thread_main, this, 0, nullptr);
    if (!thread_) say_("could not start recording race lines: reopen this window");
}

PathRecorder::Packet RaceLines::telemetry() const {
    Lock::Hold hold(lock_);
    return packet_;
}

std::shared_ptr<const RacePath> RaceLines::newest() const {
    Lock::Hold hold(lock_);
    return newest_;
}

void RaceLines::publish(const PathRecorder::Packet& p) {
    Lock::Hold hold(lock_);
    packet_ = p;
}

void RaceLines::refresh_newest() {
    if (!disk_.refresh()) return;
    if (const auto line = disk_.line())
        sayf(detail_, "latest race line: %s, game clock %.2f to %.2f%s, %.0f m, car %d", line->name().c_str(),
             line->clock_offset() + line->start_time(), line->clock_offset() + line->end_time(),
             line->timed() ? "" : " (NOT known)", line->length(), line->car());
    else sayf(detail_, "no race line saved");
    Lock::Hold hold(lock_);
    newest_ = disk_.line();
}

DWORD WINAPI RaceLines::thread_main(LPVOID self) {
    static_cast<RaceLines*>(self)->run();
    return 0;
}

void RaceLines::run() {
    GameProcess game;
    GameClock clock(game);
    rec_.set_clock([&](float& t) { return game.pid() && clock.read(t); });
    bool was_racing = false;
    DWORD packet_at = GetTickCount(), checked_at = packet_at;
    while (!quit_) {
        if (game.pid() != pid_) game.open(pid_);
        rec_.wait(WAIT_MS);
        const DWORD now = GetTickCount();
        if (rec_.poll()) packet_at = now;
        PathRecorder::Packet p = rec_.last();
        if (now - packet_at > STOPPED_MS) p.racing = false;
        // The line saved at a pause is there before anyone hears of the pause.
        if (!p.racing && (was_racing || now - checked_at >= CHECK_MS)) refresh_newest(), checked_at = now;
        if (p.racing != was_racing)
            sayf(detail_, "Data Out: %s", !p.racing ? "not driving" : p.position ? "driving in an event" : "driving outside an event");
        was_racing = p.racing;
        publish(p);
    }
    rec_.set_clock(nullptr);
}
