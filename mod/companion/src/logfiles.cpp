#include "logfiles.h"
#include "logqueue.h"
#include <windows.h>
#include <ctime>
#include <set>

namespace {
const char* END = ".log";
const char* EARLIER_END = "-earlier.log";
const size_t NAME = sizeof "roadside-YYYYMMDD-HHMMSS" - 1;   // length of a session's name

// The sessions that have files in `dir`, oldest first.
std::set<std::string> sessions(const std::string& dir) {
    std::set<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\roadside-*.log").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string name = fd.cFileName, end = name.size() > NAME ? name.substr(NAME) : "";
        const bool time = name.substr(0, NAME).find_first_not_of("0123456789-", sizeof "roadside-" - 1) == std::string::npos;
        if (time && (end == END || end == EARLIER_END)) out.insert(name.substr(0, NAME));
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return out;
}

// A name for a session that starts now; a second later if that one is taken.
std::string new_session(const std::set<std::string>& taken) {
    for (std::time_t t = std::time(nullptr);; ++t) {
        char name[64];
        std::strftime(name, sizeof name, "roadside-%Y%m%d-%H%M%S", std::localtime(&t));
        if (!taken.count(name)) return name;
    }
}
}  // namespace

LogFiles::LogFiles(std::string dir, std::string heading, bool reopened, uint64_t most_bytes)
    : dir_(std::move(dir)), heading_(std::move(heading)), most_bytes_(most_bytes) {
    CreateDirectoryA(dir_.c_str(), nullptr);
    const std::set<std::string> there = sessions(dir_);
    session_ = reopened && !there.empty() ? *there.rbegin() : new_session(there);
    open("ab");
    put(log_stamp() + heading_ + "\n");
    delete_old();
}

LogFiles::~LogFiles() {
    if (file_) std::fclose(file_);
}

void LogFiles::open(const char* mode) {
    file_ = std::fopen(path(END).c_str(), mode);
    size_ = 0;
    if (!file_) return;
    std::fseek(file_, 0, SEEK_END);
    size_ = uint64_t(std::ftell(file_));
}

void LogFiles::put(const std::string& text) {
    if (!file_) return;
    std::fwrite(text.data(), 1, text.size(), file_);
    std::fflush(file_);
    size_ += text.size();
}

void LogFiles::write(const std::string& text) {
    if (!file_) open("ab");   // the folder may be back
    if (size_ > 0 && size_ + text.size() > most_bytes_) next_file();
    put(text);
}

void LogFiles::next_file() {
    std::fclose(file_);
    MoveFileExA(path(END).c_str(), path(EARLIER_END).c_str(), MOVEFILE_REPLACE_EXISTING);
    open("wb");   // starts over even if the move failed: the limit holds
    put(log_stamp() + heading_ + " (goes on from the file \"earlier\")\n");
}

void LogFiles::delete_old() const {
    const std::set<std::string> all = sessions(dir_);
    size_t extra = all.size() > size_t(KEEP) ? all.size() - KEEP : 0;
    for (auto s = all.begin(); extra > 0 && s != all.end(); ++s) {
        if (*s == session_) continue;   // the PC's clock was set back
        for (const char* end : {END, EARLIER_END}) DeleteFileA((dir_ + "\\" + *s + end).c_str());
        --extra;
    }
}
