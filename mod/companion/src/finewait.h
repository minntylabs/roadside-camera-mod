// Short waits that last as long as asked. Sleep() on Windows only wakes at
// the system timer's ticks (15.6 ms apart), so Sleep(16) often takes 31 ms:
// the zoom then moved in visible steps. timeBeginPeriod() is no cure, as
// Windows 11 may ignore it while the program's window is covered by the game.
#pragma once
#include <windows.h>

class FineWait {
public:
    FineWait();
    ~FineWait();
    FineWait(const FineWait&) = delete;
    FineWait& operator=(const FineWait&) = delete;
    void ms(int n) const;

private:
    HANDLE timer_;   // null (before Windows 10 1803): Sleep() is used
};
