// How the parts of the mod tell what they do without knowing about the log
// (activity.h): each is handed a Say for plain messages to the player and one
// for details, which only go to the log file. Left out: it tells nothing.
// Both may be called from any thread and never wait.
#pragma once
#include <cstdarg>
#include <cstdio>
#include <functional>

using Say = std::function<void(const char*)>;

// Says a line made as by printf().
__attribute__((format(__MINGW_PRINTF_FORMAT, 2, 3))) inline void sayf(const Say& say, const char* fmt, ...) {
    if (!say) return;
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    say(line);
}

// Keeps a line that could come at every step from flooding the log.
class Seldom {
public:
    explicit Seldom(double gap) : gap_(gap) {}
    // Time (s) for another one? At most one per gap.
    bool ok(double now) {
        if (now < next_) return false;
        next_ = now + gap_;
        return true;
    }

private:
    const double gap_;
    double next_ = 0;
};
