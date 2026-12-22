// Wine only (mod/linux/tests/linux_test.sh runs it with a stand-in Steam):
// has the Linux launcher in the given folder start the game or the reopening
// script, as roadside.exe does. Built without a console, as that is: Wine
// treats the output of Linux programs differently then. Writes what came of
// it, and how long it took, to a file.
// Usage: handoff_test <mod folder> <result file> start|reopen
#include <cstdio>
#include <memory>
#include <string>

#include "../src/proton.h"

// Asks as the window does: the answer comes as a message.
static HandoffAnswer ask(Handoff what, const char* mod_dir) {
    HandoffAnswer a;
    HWND w = CreateWindowA("STATIC", "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    a.why = "no window";
    if (!w) return a;
    a.why = "no thread";
    if (!request_handoff(w, WM_APP, what, mod_dir)) return a;
    MSG m;
    while (GetMessageA(&m, w, 0, 0) > 0) {
        if (m.message != WM_APP) continue;
        std::unique_ptr<HandoffAnswer> got(reinterpret_cast<HandoffAnswer*>(m.lParam));
        return *got;
    }
    return a;
}

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const DWORD start = GetTickCount();
    const HandoffAnswer a = ask(argv[3] == std::string("reopen") ? Handoff::Reopen : Handoff::StartGame, argv[1]);
    const DWORD took = GetTickCount() - start;
    FILE* f = std::fopen(argv[2], "wb");
    if (!f) return 2;
    std::fprintf(f, "%s\n%s\n", a.ok ? "ok" : a.why.c_str(), took < 2000 ? "quick" : "slow");
    std::fclose(f);
    return a.ok ? 0 : 1;
}
