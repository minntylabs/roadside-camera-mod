#include "finewait.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION   // older SDK headers
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

FineWait::FineWait()
    : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                    SYNCHRONIZE | TIMER_MODIFY_STATE)) {}

FineWait::~FineWait() {
    if (timer_) CloseHandle(timer_);
}

void FineWait::ms(int n) const {
    LARGE_INTEGER due;
    due.QuadPart = -10000LL * n;   // from now, in 100 ns units
    if (!timer_ || !SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE) ||
        WaitForSingleObject(timer_, INFINITE) != WAIT_OBJECT_0)
        Sleep(DWORD(n));
}
