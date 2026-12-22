// Wine only (mod/linux/tests/linux_test.sh runs it with a stand-in Steam):
// asks the Linux launcher in the given folder to start the game, as
// roadside.exe does. Usage: handoff_test <mod folder>
#include <cstdio>
#include <string>

#include "../src/proton.h"

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::string why;
    const bool ok = start_game_detached(argv[1], why);
    std::printf("%s\n", ok ? "asked Steam" : why.c_str());
    return ok ? 0 : 1;
}
