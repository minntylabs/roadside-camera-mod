#include "gameclock.h"
#include "gameaddr.h"
#include <cmath>

bool GameClock::read(float& secs) const {
    uint64_t obj = 0;
    if (!g_.get(g_.base() + gameaddr::CLOCK_ROOT, obj) || !obj || !g_.get(obj + gameaddr::CLOCK, secs)) return false;
    return std::isfinite(secs) && secs > 1.5f;
}
