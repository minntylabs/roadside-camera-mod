#include "searchthread.h"

SearchThread::~SearchThread() {
    cancel();
    if (thread_) WaitForSingleObject(thread_, INFINITE), CloseHandle(thread_);
}

bool SearchThread::running() {
    if (!thread_) return false;
    if (WaitForSingleObject(thread_, 0) != WAIT_OBJECT_0) return true;
    CloseHandle(thread_);
    thread_ = nullptr;
    return false;
}

bool SearchThread::start(Work work) {
    if (running()) return false;
    work_ = std::move(work);
    stop_ = false;
    thread_ = CreateThread(nullptr, 0, thread_main, this, 0, nullptr);
    if (!thread_) return false;
    SetThreadPriority(thread_, THREAD_PRIORITY_BELOW_NORMAL);
    return true;
}

DWORD WINAPI SearchThread::thread_main(LPVOID p) {
    auto* self = static_cast<SearchThread*>(p);
    self->work_(self->stop_);
    return 0;
}
