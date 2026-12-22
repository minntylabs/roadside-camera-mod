// Activity log shared by the camera thread, the installer and the settings
// window. Plain messages go to the log file and are queued for the window to
// show; details go to the file only (logfiles.h). Any thread may call it, and
// none ever waits for the disk (logqueue.h).
#pragma once
#include "lock.h"
#include "logfiles.h"
#include "logqueue.h"
#include <string>
#include <vector>

class Activity {
public:
    // `log_dir`: the folder for the log files; `heading`: which version runs,
    // and where. `reopened`: goes on with the last session's file.
    Activity(const std::string& log_dir, const std::string& heading, bool reopened = false);
    Activity(const Activity&) = delete;
    Activity& operator=(const Activity&) = delete;
    void say(const std::string& line);
    void sayf(const char* fmt, ...);
    // For the file only.
    void detail(const std::string& line) { queue_.add(line); }
    // Lines said since the last call (oldest first), without details.
    std::vector<std::string> take();
    // Windows may end the program any moment: waits a little until the file
    // is up to date. (Not needed before the destructor.)
    void flush() { queue_.flush(2000); }

private:
    LogFiles files_;            // the queue's thread writes to it
    LogQueue queue_;
    Lock lock_;
    std::vector<std::string> pending_;
};
