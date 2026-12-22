#include "gamewatch.h"
#include "gameproc.h"
#include "proton.h"

static const DWORD EVERY_MS = 1000, STOP_MS = 1000;

struct GameWatch::Job {
    HWND window = nullptr;
    UINT message = 0;
    HANDLE quit = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    ~Job() {
        if (quit) CloseHandle(quit);
    }
};

bool GameWatch::start(HWND window, UINT message) {
    stop();
    job_ = std::make_shared<Job>();
    job_->window = window, job_->message = message;
    if (!job_->quit) return false;
    auto* own = new std::shared_ptr<Job>(job_);   // the thread's share
    thread_ = CreateThread(nullptr, 0, thread_main, own, 0, nullptr);
    if (!thread_) delete own;
    return thread_ != nullptr;
}

void GameWatch::stop() {
    if (!thread_) return;
    SetEvent(job_->quit);
    WaitForSingleObject(thread_, STOP_MS);
    CloseHandle(thread_);
    thread_ = nullptr;
}

DWORD WINAPI GameWatch::thread_main(LPVOID p) {
    auto* own = static_cast<std::shared_ptr<Job>*>(p);
    const std::shared_ptr<Job> job = *own;
    delete own;
    const bool proton = under_proton();
    LaunchWatch launches;
    while (WaitForSingleObject(job->quit, EVERY_MS) == WAIT_TIMEOUT) {
        const DWORD game = game_pid();
        const bool launch = proton && launches.new_launch(game != 0);
        PostMessageA(job->window, job->message, game, launch);
    }
    return 0;
}
