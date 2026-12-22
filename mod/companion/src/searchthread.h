// Runs one memory search at a time on a thread of its own: searches take
// seconds in all, and the camera loop must write the zoom in every frame
// meanwhile. All calls come from the camera thread. Declare it after the data
// its work uses: its destructor waits for the thread.
#pragma once
#include <windows.h>
#include <atomic>
#include <functional>

class SearchThread {
public:
    // The work: ends soon after `stop` turns true.
    using Work = std::function<void(const std::atomic<bool>& stop)>;

    SearchThread() = default;
    ~SearchThread();   // stops the search and waits for its thread
    SearchThread(const SearchThread&) = delete;
    SearchThread& operator=(const SearchThread&) = delete;

    // Also true while a cancelled search has not quite ended.
    bool running();
    // False if it can't: one is still running.
    bool start(Work work);
    // Gives the search up without waiting.
    void cancel() { stop_ = true; }

private:
    static DWORD WINAPI thread_main(LPVOID self);

    HANDLE thread_ = nullptr;
    std::atomic<bool> stop_{false};
    Work work_;
};
