// Searches the game's memory for live replay cameras (camcheck.h) in the
// background (searchthread.h), so that a shot on screen keeps moving. Only
// reads the game, through a handle of its own. All calls come from the camera
// thread.
#pragma once
#include "lock.h"
#include "memscan.h"
#include "say.h"
#include "searchthread.h"
#include <string>
#include <vector>

class CameraSearch {
public:
    enum class Kind {
        Waiting,     // no camera of ours yet: any will do, wherever it may be
        Following,   // a new one beside the one in use: all memory, only cameras with a valid view (quicker)
    };
    // `detail`: told of every search, also from its thread.
    explicit CameraSearch(Say detail = {}) : detail_(std::move(detail)), high_(game_) { high_.restart(LOW_END); }

    // `known`: cameras not to report again; `why`: for the log. False if it can't yet: another
    // search has not quite ended (ask again).
    bool start(DWORD pid, Kind kind, std::vector<uint64_t> known, const std::string& why);
    bool running() { return thread_.running(); }
    void stop() { thread_.cancel(); }   // without waiting
    // The cameras found since the last call, also while the search runs.
    std::vector<uint64_t> take();

private:
    static constexpr uint64_t LOW_END = uint64_t(1) << 32;   // under Proton the live camera is below this
    void run(Kind kind, const std::atomic<bool>& stop);
    void search(Kind kind, const std::atomic<bool>& stop);
    void examine(uint64_t a, const double* v, size_t n, bool in_use);
    void report(uint64_t live);

    const Say detail_;
    // The thread's, until it has ended:
    GameProcess game_;
    MemScanner high_;                   // place reached above LOW_END, where the camera is on Windows
    std::vector<uint64_t> known_;
    std::vector<uint64_t> at_marker_;   // this search's copies of our markers

    Lock lock_;
    std::vector<uint64_t> found_;       // shared
    SearchThread thread_;               // last: ends before the rest goes
};
