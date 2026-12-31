#include "spots.h"

namespace {
const double HIST_SECS = 0.8;   // speed measured over this much wall time
const double MIN_SPEED = 2.0;   // m/s: slower (or paused) -> keep the shot
const double BACK = 20.0;       // m: car this far before the shot began -> replay jumped back
const double RESTART_BACK = 2.0, RESTART_PROG = 100.0;   // s, m: one jump back this far, to the line's start -> restart
}  // namespace

void PathSpots::notice_restart(double t, double prog) {
    if (timing_ && t < last_t_ - RESTART_BACK && prog < RESTART_PROG) planner_.reset();
    timing_ = true, last_t_ = t;
}

void PathSpots::start(const Shot& next, double prog, Shot& shot) {
    shot = shot_ = next;
    start_prog_ = prog;
    have_ = true;
}

bool PathSpots::update(double now, double t, double prog, Shot& shot) {
    notice_restart(t, prog);
    if (!have_) {   // just picked: don't wait for the replay to play
        start(planner_.opening(prog, t), prog, shot);
        return true;
    }
    while (!hist_.empty() && now - hist_.front().first >= HIST_SECS) hist_.pop_front();
    hist_.push_back({now, prog});
    double dt = now - hist_.front().first;
    if (dt < 0.3) return false;
    double speed = (prog - hist_.front().second) / dt;
    if (speed <= MIN_SPEED) return false;
    if (start_prog_ - BACK < prog && prog < shot_.end_s) return false;   // shot still on
    start(planner_.next(prog, speed, t), prog, shot);
    return true;
}
