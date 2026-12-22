#include "activity.h"
#include <cstdarg>
#include <cstdio>
#include <ctime>

Activity::Activity(const std::string& log_dir, const std::string& heading, bool reopened)
    : files_(log_dir, heading, reopened), queue_([this](const std::string& text) { files_.write(text); }) {}

void Activity::say(const std::string& line) {
    char stamp[16];
    std::time_t t = std::time(nullptr);
    Lock::Hold hold(lock_);
    std::strftime(stamp, sizeof stamp, "%H:%M:%S ", std::localtime(&t));
    queue_.add(line);   // inside the lock: the same order in the file and the window
    pending_.push_back(stamp + line);
    if (pending_.size() > 500) pending_.erase(pending_.begin(), pending_.begin() + 250);
}

void Activity::sayf(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    say(buf);
}

std::vector<std::string> Activity::take() {
    Lock::Hold hold(lock_);
    std::vector<std::string> out;
    out.swap(pending_);
    return out;
}
