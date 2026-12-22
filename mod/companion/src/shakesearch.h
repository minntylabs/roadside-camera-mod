// Looks through the game's memory for the shake records of one slot's cameras
// (shake.h) in the background (searchthread.h). Only reads the game, through a
// handle of its own. All calls come from the camera thread.
#pragma once
#include "gameproc.h"
#include "say.h"
#include "searchthread.h"
#include <cstdint>
#include <vector>

class ShakeSearch {
public:
    // `detail`: told of every search, also from its thread.
    explicit ShakeSearch(Say detail = {}) : detail_(std::move(detail)) {}
    // Starts looking for `slot`'s records in the game `pid`; `why`: for the
    // log. False if it can't
    // yet: a cancelled search has not quite ended (ask again).
    bool start(DWORD pid, int slot, const char* why);
    // The slot being looked for, or -1.
    int slot() const { return slot_; }
    // True once the search is over: `found` = addresses of Freq1 in each record.
    bool take(std::vector<uint64_t>& found);
    // Gives the search up without waiting; its result is never handed out.
    void cancel();

private:
    void run(int slot, const std::atomic<bool>& stop);

    const Say detail_;
    int slot_ = -1;
    int count_ = 0;                 // searches so far
    GameProcess game_;              // the thread's, like found_, until it has ended
    std::vector<uint64_t> found_;
    SearchThread thread_;           // last: ends before the rest goes
};
