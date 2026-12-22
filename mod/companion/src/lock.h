// A lock for data that two threads share: Lock::Hold keeps it for a scope.
#pragma once
#include <windows.h>

class Lock {
public:
    Lock() { InitializeCriticalSection(&section_); }
    ~Lock() { DeleteCriticalSection(&section_); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;

    class Hold {
    public:
        explicit Hold(Lock& l) : lock_(l) { EnterCriticalSection(&lock_.section_); }
        ~Hold() { LeaveCriticalSection(&lock_.section_); }
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

    private:
        Lock& lock_;
    };

private:
    CRITICAL_SECTION section_;
};
