// Records race lines and keeps the newest one loaded (pathstore.h), on a
// thread of its own: neither the camera nor the window ever waits for the disk.
#pragma once
#include "lock.h"
#include "pathstore.h"
#include <atomic>
#include <memory>

class RaceLines {
public:
    // `say`, `detail` (for the log file only): called from both threads.
    RaceLines(std::string dir, Say say, Say detail = {});
    ~RaceLines();   // saves the open line
    RaceLines(const RaceLines&) = delete;
    RaceLines& operator=(const RaceLines&) = delete;

    // Loads the newest line and starts recording.
    void start(int port = 5300);
    // The game to read the clock from (gameclock.h); 0: not running.
    void set_game(DWORD pid) { pid_ = pid; }
    // The newest Data Out values. Not "racing" once the data has stopped.
    PathRecorder::Packet telemetry() const;
    // The newest saved line; null if there is none.
    std::shared_ptr<const RacePath> newest() const;

private:
    static DWORD WINAPI thread_main(LPVOID self);
    void run();
    void publish(const PathRecorder::Packet& p);
    void refresh_newest();

    const std::string dir_;
    const Say say_, detail_;
    PathRecorder rec_;              // the thread's once it runs, like disk_
    NewestLine disk_;
    std::atomic<DWORD> pid_{0};
    std::atomic<bool> quit_{false};
    HANDLE thread_ = nullptr;

    mutable Lock lock_;             // for what follows
    PathRecorder::Packet packet_;
    std::shared_ptr<const RacePath> newest_;
};
