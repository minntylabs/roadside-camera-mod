#include "frameclock.h"
#include <algorithm>
#include <cmath>

namespace {
const double SNAP = 0.1;    // s: further from the clock than this: a cut or restart, follow at once
const double STILL = 0.1;   // s without a new clock value: paused
const double EVEN = 0.4;    // a step this near (share) to the expected one is a normal one
const double PULL = 0.05;   // share of the distance to the clock made up per frame
const double LEARN = 0.1;   // how fast the usual step and frame time are learnt
const int NEW_PACE = 3;     // this many unusual frames in a row: rewind, slow motion, another frame rate

bool near_to(double v, double want) { return std::fabs(v - want) <= EVEN * std::fabs(want); }
}  // namespace

void FrameClock::start(double now, double clock) {
    started_ = true, pending_ = false, odd_ = 0;
    at_ = est_ = clock_ = clock, seen_ = now;
}

bool FrameClock::step(double now, double clock) {
    if (!started_) return start(now, clock), true;
    if (clock == clock_) {
        if (pending_ && now >= seen_ + frame_ / 2) return pending_ = false, true;
        return !pending_ && now - seen_ > STILL;   // paused: the shot may still change
    }
    const double wall = now - seen_, moved = clock - clock_;
    if (wall > STILL) return start(now, clock), true;
    const double expected = step_ * wall / frame_;
    const bool even = near_to(moved, step_) || near_to(moved, expected);
    const bool usual = even && near_to(wall, frame_);
    odd_ = usual ? 0 : odd_ + 1;
    if (usual) {
        step_ += LEARN * (moved - step_), frame_ += LEARN * (wall - frame_);
    } else if (odd_ >= NEW_PACE) {
        start(now, clock);
        step_ = moved, frame_ = std::max(wall, 0.001);
        at_ = est_ + step_;
        return true;
    }
    if (std::fabs(clock - (est_ + expected)) > SNAP) {
        const int odd = odd_;
        start(now, clock);
        odd_ = odd;   // a fast rewind gets here on its way to NEW_PACE
        return true;
    }
    est_ += even ? moved : expected;
    est_ += PULL * (clock - est_);
    clock_ = clock, seen_ = now;
    at_ = est_ + step_;
    // Still pending: not called often enough to write in between, so write
    // now, and in between again if that works out this time.
    const bool late = pending_;
    pending_ = true;
    return late;
}
