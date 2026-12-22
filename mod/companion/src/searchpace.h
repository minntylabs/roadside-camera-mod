// When to search the game's memory for the replay camera, if the trail to it
// doesn't work (camtrail.h). A search is about
// 1 s of reading, which can slow the game down even from the background, so
// this is the one place that decides, both while waiting for a pick and
// while following (director.h).
// Only while a replay of the latest race can be showing, since no other
// replay can be followed:
//   - The game's clock (gameclock.h) is within that race; the caller decides.
//   - Data Out doesn't say the car is being driven: it is all zeros while the
//     replay of an event plays. (Replays of free roam do send driving data,
//     but those are never followed.)
//   - No race is under way. A pause and a rewind also send zeros, and the
//     clock runs back during a rewind, so a race counts as under way until the
//     clock is back at its start or further back than a rewind goes (its
//     replay opens), or the car is driven outside an event.
// And only after something happened that may bring a new camera: a replay can
// be showing now but couldn't before, the clock jumped back (a replay
// restarts), stopped or started again (pause, play), or a camera was lost. A
// first search follows at once and a few more with growing gaps, as the camera
// may come a little later; then none until the next such event.
// Cameras already found are watched all the time (camwatch.h), so fewer
// searches do then. While none is known, there is one now and then as long as
// the replay plays, in case the others came too early.
#pragma once
#include "say.h"
#include <string>

class SearchPace {
public:
    explicit SearchPace(Say detail = {}) : detail_(std::move(detail)) {}
    static constexpr double GAPS[] = {0.5, 1, 2, 4, 8};   // rests between the searches after an event (s)
    static constexpr int TRIES = 6;                // searches after an event
    static constexpr int TRIES_KNOWN = 3;          // the same when a camera is known: a restart can still make another
    static constexpr double SPARE_GAP = 30;        // no camera known and the replay plays: a search this often (s)
    static constexpr double STILL = 1.0;           // the clock has stopped if it stands still this long, not just a slow frame (s)
    static constexpr double WATCH_FOR = 30;        // see expecting() (s)
    static constexpr double LONGEST_REWIND = 30;   // s; the game allows about 25

    // Where the game's clock is in the latest race.
    enum class Place { Outside, Start, Within };

    // What Data Out says now: the car is driven, and that in an event.
    void telemetry(bool racing, bool in_event);
    // The game's clock, if it could be read; call often, after telemetry().
    void game_clock(double now, bool have, float clock, Place place);
    bool driving() const { return driven_; }
    // Can a replay of the latest race be showing? If not, a search is of no use.
    bool allowed() const { return !racing() && place_ != Place::Outside; }
    // A race is under way (also paused or rewinding), or the car is driven.
    bool racing() const { return driven_ || race_on_; }
    // Time to start a search? Call often. `searching`: one is running now; the
    // rest is counted from when it was last so. `known`: a camera is known.
    bool due(double now, bool searching, bool known);
    // The search due() just asked for: what brought it, and which try it is.
    std::string reason() const;
    // The camera in use is gone or shows something else.
    void camera_lost() { news("camera lost"); }
    // One of our cameras was found: no more searches for what happened before
    // the last one.
    void camera_found() { tries_ = TRIES, watch_until_ = 0, over_ = true; }
    // Searched not long ago without finding one of ours: look at the cameras
    // known, as a pick may still make one of them ours.
    bool expecting(double now) const { return now < watch_until_; }

private:
    static constexpr double JUMP_BACK = 2.0;   // s; Rewind goes in smaller steps
    static constexpr double GONE = 0.5;        // clock or cameras unreadable this long: a menu or loading, not one failed read
    static_assert(sizeof GAPS / sizeof *GAPS == TRIES - 1);
    void note_known(double now, bool known);
    void note_allowed();        // tells when a replay can start or stop showing
    void note_over();           // tells when a series of searches has ended without a pick
    void news(const char* what) { news_ = true, why_ = what; }

    const Say detail_;
    Seldom tell_jump_{1.0};
    bool was_allowed_ = false;
    bool driven_ = false;
    bool race_on_ = false;
    float drive_clock_ = 0;     // the game's clock when the car was last driven

    Place place_ = Place::Outside;
    float clock_ = 0;           // the game's clock when last readable
    double gone_since_ = -1;    // unreadable since then (-1: it is not)
    bool told_gone_ = false;    // ...long enough to have told so
    double moved_at_ = 0;       // when it last changed
    bool stopped_ = false;

    bool known_ = false;        // a camera is known...
    double lost_since_ = -1;    // ...or was until then (-1: it still is)

    bool news_ = true;          // something happened since the last search was possible...
    const char* why_ = "the mod started";   // ...namely this, last
    bool spare_ = false;        // the last search was one now and then, without news
    bool over_ = false;         // told the end of this series
    int tries_ = 0;             // searches since then
    double searched_at_ = 0;    // the last one was running then
    double watch_until_ = 0;
};
