// Lines for the log file on their way to the disk. Any thread may add one and
// never waits for the disk: a thread of the queue's own writes them, a moment
// later, in the order they were added.
#pragma once
#include "lock.h"
#include <atomic>
#include <functional>
#include <string>

// Date and time to the millisecond, for the start of a line.
std::string log_stamp();

class LogQueue {
public:
    // Writes `text` (whole lines); called from the queue's thread only.
    using Sink = std::function<void(const std::string& text)>;
    explicit LogQueue(Sink sink);
    ~LogQueue();   // writes what is left
    LogQueue(const LogQueue&) = delete;
    LogQueue& operator=(const LogQueue&) = delete;

    void add(const std::string& line);
    // Waits until all lines added so far are written, `most_ms` at most:
    // Windows is about to end the program. False if some are not.
    bool flush(DWORD most_ms);

private:
    static DWORD WINAPI thread_main(LPVOID self);
    void run();
    void write_waiting();
    bool all_written();

    const Sink sink_;
    std::atomic<bool> quit_{false};
    HANDLE wake_ = nullptr;     // write now, don't wait for more lines
    HANDLE thread_ = nullptr;

    Lock lock_;                 // for what follows; never held while writing
    std::string waiting_;
    unsigned dropped_ = 0;      // lines lost since the disk stopped answering
    bool writing_ = false;
};
