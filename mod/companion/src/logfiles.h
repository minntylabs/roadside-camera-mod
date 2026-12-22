// The log files on disk: one per session of the mod, in a folder of their
// own, named after the time it started: roadside-YYYYMMDD-HHMMSS.log. Only the
// newest KEEP sessions stay. A file that has reached its size limit becomes
// "...-earlier.log", in place of the one before, and a new one goes on: a long
// session keeps its latest lines, at most twice the limit.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

class LogFiles {
public:
    static constexpr int KEEP = 6;                       // sessions, this one included
    static constexpr uint64_t MOST_BYTES = 2u << 20;     // per file; about 20,000 lines

    // `heading`: the first line of every file. `reopened`: goes on with the
    // newest session (Linux, proton.h) instead of starting one.
    LogFiles(std::string dir, std::string heading, bool reopened, uint64_t most_bytes = MOST_BYTES);
    ~LogFiles();
    LogFiles(const LogFiles&) = delete;
    LogFiles& operator=(const LogFiles&) = delete;

    // Adds whole lines; they are with the system when it returns, so they
    // survive if this program is killed.
    void write(const std::string& text);

private:
    std::string path(const char* end) const { return dir_ + "\\" + session_ + end; }
    void open(const char* mode);
    void put(const std::string& text);
    void next_file();
    void delete_old() const;

    const std::string dir_, heading_;
    const uint64_t most_bytes_;
    std::string session_;     // file name without its end
    FILE* file_ = nullptr;    // null: it can't be written
    uint64_t size_ = 0;
};
