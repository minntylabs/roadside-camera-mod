// Keeps an eye on the game's live replay cameras, also before the player
// picks one of the mod's camera types, so that a pick is seen within a frame
// or two instead of after a memory search. Where they are comes from a fixed
// trail (camtrail.h) or, as a backup, from a search in the background
// (camsearch.h). Read-only.
#pragma once
#include "camsearch.h"
#include "camtrail.h"

class CameraWatch {
public:
    explicit CameraWatch(const GameProcess& g, Say detail = {}) : g_(g), trail_(detail), search_(std::move(detail)) {}
    // Follows the trail and takes in what it leads to; call often while a
    // replay can be showing, before update(). False: it doesn't work, search.
    bool follow_trail(double now);
    // Is the camera at `addr` one that the trail led to, last time?
    bool from_trail(uint64_t addr) const;
    // Starts a search (`why`: for the log); false if another has not quite ended (ask again).
    bool start_search(CameraSearch::Kind kind, const std::string& why) {
        return search_.start(g_.pid(), kind, known_, why);
    }
    void stop_search() { search_.stop(); }
    bool searching() { return search_.running(); }
    // Takes in what a search has found so far; call before the rest.
    void update();
    // True if just one known camera shows one of ours now: `addr`, `slot`.
    // `not_at`: the live camera in use, left out of it.
    bool look(uint64_t& addr, int& slot, uint64_t not_at = 0) const;
    // A live camera found earlier: keep an eye on it.
    void add(uint64_t addr);
    // Live cameras showing a camera that is not one of the mod's.
    std::vector<uint64_t> showing_others() const;
    // Is there a live camera to watch, whatever it shows?
    bool knows_any() const;

private:
    const GameProcess& g_;
    // Where live cameras are or were: also those gone now, as the game may
    // well put the next one at the same place.
    std::vector<uint64_t> known_;
    CameraTrail trail_;
    std::vector<uint64_t> trail_ends_;   // the cameras the trail led to, last time
    CameraSearch search_;
};
