#include "focushelp.h"

bool StuckWatch::look(unsigned beat, bool game_in_front) {
    if (beat != beat_ || !game_in_front) {
        beat_ = beat, same_ = 0;
        return false;
    }
    if (same_ < LOOKS + 1) ++same_;   // stays above LOOKS: only one attempt
    return same_ == LOOKS;
}

bool FocusHelp::start(HWND window, Note note) {
    stop();
    job_ = std::make_shared<Job>();
    job_->window = window, job_->note = std::move(note);
    job_->quit = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    if (!job_->quit) return false;
    auto* own = new std::shared_ptr<Job>(job_);   // the thread's share
    thread_ = CreateThread(nullptr, 0, thread_main, own, 0, nullptr);
    if (!thread_) delete own;
    return thread_ != nullptr;
}

void FocusHelp::beat(DWORD game_pid) {
    if (!job_) return;
    job_->game = game_pid;
    ++job_->beat;
}

void FocusHelp::stop() {
    if (!thread_) return;
    SetEvent(job_->quit);
    WaitForSingleObject(thread_, 1000);
    CloseHandle(thread_);
    thread_ = nullptr;
}

DWORD WINAPI FocusHelp::thread_main(LPVOID p) {
    auto* own = static_cast<std::shared_ptr<Job>*>(p);
    const std::shared_ptr<Job> job = *own;
    delete own;
    const DWORD window_thread = GetWindowThreadProcessId(job->window, nullptr);
    StuckWatch stuck;
    while (WaitForSingleObject(job->quit, EVERY_MS) == WAIT_TIMEOUT) {
        DWORD pid = 0;
        if (HWND front = GetForegroundWindow()) GetWindowThreadProcessId(front, &pid);
        if (!stuck.look(job->beat, pid && pid == job->game)) continue;
        // Joined to the window thread's input, Wine allows this only if the
        // player's last action was meant for the mod: a mod that is merely
        // slow never takes the keyboard from the game. (Putting the mod's own
        // window in front here is a race that the game often wins.)
        AttachThreadInput(GetCurrentThreadId(), window_thread, TRUE);
        const bool ok = SetForegroundWindow(GetDesktopWindow());
        AttachThreadInput(GetCurrentThreadId(), window_thread, FALSE);
        job->note(ok ? "window: was stuck waiting for the game to let go of the mouse, helped it out"
                     : "window: does not answer while the game is in front, left alone");
    }
    return 0;
}
