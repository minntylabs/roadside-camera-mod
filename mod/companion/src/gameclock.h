// The game's running clock (float32 seconds). It ticks in free roam and
// during races, and an EVENT replay restores it: the replay starts at the
// value the race started at, freezes on pause, runs back while Rewind is
// held and returns to the start value on Restart. So, for a race whose
// line was recorded with the clock offset (clock - Data Out race time),
// race time in its replay = clock - offset. See README "Replay playback
// clock" for how it was found.
#pragma once
#include "gameproc.h"

class GameClock {
public:
    explicit GameClock(const GameProcess& g) : g_(g) {}
    // Current clock (s). False if unreadable, or 0.0 / 1.0 as briefly
    // shown in menus and while loading.
    bool read(float& secs) const;

private:
    const GameProcess& g_;
};
