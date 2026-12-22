// The camera work of roadside.exe on its own thread: waits for the game and
// runs the Roadside camera in replays (director.h). Whatever takes long runs
// on other threads: race lines (racelines.h), memory searches (searchthread.h). The settings window hands it new settings at any
// time; they take effect within a frame.
#pragma once
#include "activity.h"
#include "settings.h"
#include <windows.h>
#include <string>

class Engine {
public:
    // `dir`: the program's folder (race lines go to dir\paths).
    // `debug`: log the car and Data Out once a second.
    Engine(std::string dir, Activity& log, const Settings& settings, bool debug);
    ~Engine();   // stops the thread
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    void start();
    void stop();
    // Thread-safe: the thread picks the copy up at its next step.
    void set_settings(const Settings& s);

private:
    static DWORD WINAPI thread_main(LPVOID self);
    void run();
    bool quitting() const { return InterlockedCompareExchange(const_cast<LONG*>(&quit_), 0, 0) != 0; }
    bool take_settings(Settings& into);

    std::string dir_;
    Activity& log_;
    bool debug_;
    CRITICAL_SECTION lock_;
    Settings shared_;
    bool changed_ = true;
    LONG quit_ = 0;
    HANDLE thread_ = nullptr;
};
