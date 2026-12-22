// Linux only: helps the settings window out of a wait without end. Proton
// holds the mouse pointer for a full-screen game in front. When the player
// switches straight from the game to the mod, Wine's window code, on the
// mod's window thread, waits for the pointer to be let go before it takes the
// keyboard (wait_grab_pointer in winex11.drv), and the game never lets go: the
// mod is on top but frozen. A thread of its own notices this and tells Wine
// that no program is in front for a moment: the game lets go, and the wait
// ends with the mod in front, as the player wanted.
#pragma once
#include <windows.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>

// Is the window thread stuck? Looked at every EVERY_MS. Counts looks, not
// time: when the whole computer stands still, that is no sign.
class StuckWatch {
public:
    static const int LOOKS = 5;
    // `beat`: changes whenever the window thread is alive. True once per
    // stand-still, and only with the game in front.
    bool look(unsigned beat, bool game_in_front);

private:
    unsigned beat_ = 0;
    int same_ = 0;
};

class FocusHelp {
public:
    static const DWORD EVERY_MS = 100;
    using Note = std::function<void(const std::string&)>;   // for the log file; called on the helper's thread

    FocusHelp() = default;
    ~FocusHelp() { stop(); }
    FocusHelp(const FocusHelp&) = delete;
    FocusHelp& operator=(const FocusHelp&) = delete;

    bool start(HWND window, Note note);
    // The window thread is alive; the game's process id (0: not running).
    void beat(DWORD game_pid);
    void stop();

private:
    struct Job {
        HWND window = nullptr;
        Note note;
        HANDLE quit = nullptr;
        std::atomic<unsigned> beat{0};
        std::atomic<DWORD> game{0};
        ~Job() {
            if (quit) CloseHandle(quit);
        }
    };
    static DWORD WINAPI thread_main(LPVOID job);

    std::shared_ptr<Job> job_;   // all the thread uses
    HANDLE thread_ = nullptr;
};
