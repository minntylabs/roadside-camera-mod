#include "logqueue.h"
#include <cstdio>

namespace {
const DWORD EVERY_MS = 250;              // lines reach the disk within about this time
const size_t MOST_WAITING = 1u << 20;    // bytes; only if the disk stops answering
}  // namespace

std::string log_stamp() {
    FILETIME utc;
    SYSTEMTIME t, local;
    GetSystemTimePreciseAsFileTime(&utc);   // GetLocalTime() moves in steps of 16 ms on Windows
    if (!FileTimeToSystemTime(&utc, &t) || !SystemTimeToTzSpecificLocalTime(nullptr, &t, &local)) GetLocalTime(&local);
    char buf[80];
    std::snprintf(buf, sizeof buf, "%04u-%02u-%02u %02u:%02u:%02u.%03u ", local.wYear, local.wMonth, local.wDay,
                  local.wHour, local.wMinute, local.wSecond, local.wMilliseconds);
    return buf;
}

LogQueue::LogQueue(Sink sink) : sink_(std::move(sink)) {
    wake_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (wake_) thread_ = CreateThread(nullptr, 0, thread_main, this, 0, nullptr);
}

LogQueue::~LogQueue() {
    quit_ = true;
    if (thread_) SetEvent(wake_), WaitForSingleObject(thread_, INFINITE), CloseHandle(thread_);
    else write_waiting();
    if (wake_) CloseHandle(wake_);
}

void LogQueue::add(const std::string& line) {
    Lock::Hold hold(lock_);   // the time is taken inside, so that times never run back
    if (waiting_.size() > MOST_WAITING) {
        ++dropped_;
        return;
    }
    if (dropped_) waiting_ += log_stamp() + "(" + std::to_string(dropped_) + " lines lost: the disk was too slow)\n", dropped_ = 0;
    waiting_ += log_stamp() + line + "\n";
}

void LogQueue::write_waiting() {
    std::string text;
    {
        Lock::Hold hold(lock_);
        text.swap(waiting_);
        writing_ = !text.empty();
    }
    if (text.empty()) return;
    sink_(text);
    Lock::Hold hold(lock_);
    writing_ = false;
}

bool LogQueue::all_written() {
    Lock::Hold hold(lock_);
    return waiting_.empty() && !writing_;
}

bool LogQueue::flush(DWORD most_ms) {
    if (!thread_) return write_waiting(), true;
    const DWORD from = GetTickCount();
    SetEvent(wake_);
    while (!all_written()) {
        if (GetTickCount() - from >= most_ms) return false;
        Sleep(5);
    }
    return true;
}

DWORD WINAPI LogQueue::thread_main(LPVOID self) {
    static_cast<LogQueue*>(self)->run();
    return 0;
}

void LogQueue::run() {
    for (bool last = false; !last;) {
        WaitForSingleObject(wake_, EVERY_MS);
        last = quit_;   // read first: then nothing can come after this round
        write_waiting();
    }
}
