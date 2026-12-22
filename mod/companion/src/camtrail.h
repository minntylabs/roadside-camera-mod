// The trail to the game's live replay cameras: from a fixed place in the
// game's program over one pointer to the next (gameaddr.h). A few reads
// instead of a search through all memory (camsearch.h), which is only the
// backup for when the trail doesn't work, e.g. after a game update. Read-only.
//
// Good means that the right kinds of objects are there. It does NOT mean that
// a replay is showing: the replay camera is made soon after the game starts
// and keeps the last camera it showed, also in menus and while driving.
#pragma once
#include "gameproc.h"
#include "say.h"
#include <string>
#include <vector>

// What the trail leads to just now.
struct TrailEnd {
    enum class State {
        Good,
        Empty,        // a pointer is missing: the game is still starting, or the trail is out of date
        WrongClass,   // something else stands there: the trail is out of date
    };
    State state = State::Empty;
    std::vector<uint64_t> live;   // Good: the live positions (livecam.h) of the replay cameras
    std::string problem;          // not Good: what is wrong, for the log
};
TrailEnd follow_trail(const GameProcess& g);

// Can the trail be relied on, or must the memory be searched? Tells the log
// once when that changes.
class CameraTrail {
public:
    static constexpr double PATIENCE = 1.0;   // s; a trail that worked may fail this long before it counts

    explicit CameraTrail(Say detail = {}) : detail_(std::move(detail)) {}
    // What the trail leads to now. Call often, but only while a replay can be
    // showing: before that it may well be empty.
    void note(double now, const TrailEnd& end);
    bool works() const { return works_; }

private:
    const Say detail_;
    bool works_ = false;
    bool told_failure_ = false;
    double failing_since_ = -1;   // -1: it is good
};
