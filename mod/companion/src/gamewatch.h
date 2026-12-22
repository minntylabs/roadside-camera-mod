// Looks once a second whether the game is running and, on Linux, whether
// Steam is starting it (proton.h), on a thread of its own: both go through
// lists of running programs, and one slow answer would freeze the window.
#pragma once
#include <windows.h>
#include <memory>

class GameWatch {
public:
    GameWatch() = default;
    ~GameWatch() { stop(); }
    GameWatch(const GameWatch&) = delete;
    GameWatch& operator=(const GameWatch&) = delete;

    // Posts `message` to `window` after each look: wParam = the game's
    // process id (0: not running), lParam = a new start by Steam is waiting for this program to
    // close (repeated for as long as that is so; never on Windows).
    bool start(HWND window, UINT message);
    // Ends the thread. One stuck in a look is left behind after a moment,
    // so that closing the window never hangs.
    void stop();

private:
    struct Job;   // all the thread uses: it may outlive this object
    static DWORD WINAPI thread_main(LPVOID job);

    std::shared_ptr<Job> job_;
    HANDLE thread_ = nullptr;
};
