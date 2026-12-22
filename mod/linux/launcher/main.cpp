// roadside_linux_launcher: opens roadside.exe (a Windows program, in the same
// folder) on Linux / Steam Deck, with the Proton and the Windows files that
// Steam uses for the game, so that it joins the game's Wine session and can
// open the game process. Adds nothing to the system.
//
// Usage: roadside_linux_launcher [options for roadside.exe]
// reopen_linux.sh uses it too. STEAM and PROTON in the environment replace the
// Steam folder and the proton script it would find.
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <unistd.h>

#include "message.h"
#include "steam_search.h"

namespace {
std::string env(const char* name) {
    const char* v = std::getenv(name);
    return v ? v : "";
}

std::string problem(const GameSetup& s) {
    switch (s.found) {
        case Found::Ok: break;
        case Found::NoSteam:
            return "Steam was not found. The mod needs the Steam version of Forza Horizon 6.";
        case Found::SealedSteam:
            return "Your Steam was installed as a Flatpak or Snap. The mod does not support that yet: "
                   "it needs the normal version of Steam.";
        case Found::NoGame:
            return "Forza Horizon 6 was not found in your Steam games. Install it in Steam first.";
        case Found::NeverStarted:
            return "Start Forza Horizon 6 once through Steam, close it, then open the mod again. "
                   "Steam sets up files on the first start that the mod needs.";
        case Found::NoProton:
            return "The Proton version that Forza Horizon 6 last used is no longer there:\n" + s.proton +
                   "\n\nStart the game once through Steam, close it, then open the mod again.";
    }
    return "";
}

// Returns only if it fails.
//
// Uses "proton runinprefix" (plain wine), NOT "proton run": "run" first
// re-syncs the prefix (rewrites d3d12/dxgi/nvapi DLLs in system32 while the
// game has them loaded) and starts a second steam.exe in the game's session;
// every game crash so far came 1-2 min after a "proton run".
void start(const GameSetup& s, const std::string& exe, char** options) {
    setenv("STEAM_COMPAT_DATA_PATH", s.compat_data.c_str(), 1);
    setenv("STEAM_COMPAT_CLIENT_INSTALL_PATH", s.steam.c_str(), 1);
    // Wine needs the program's absolute path (a relative one fails silently).
    std::vector<char*> argv = {const_cast<char*>(s.proton.c_str()), const_cast<char*>("runinprefix"),
                               const_cast<char*>(exe.c_str())};
    for (; *options; ++options) argv.push_back(*options);
    argv.push_back(nullptr);
    execv(argv[0], argv.data());
}
}  // namespace

int main(int argc, char** argv) {
    std::error_code e;
    std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", e);
    std::filesystem::path dir = e ? std::filesystem::current_path(e) : self.parent_path();
    std::string log = dir / "roadside_linux_launcher.log";
    std::string exe = dir / "roadside.exe";
    std::filesystem::remove(log, e);   // an old problem

    if (!std::filesystem::exists(exe, e)) {
        show_problem("roadside.exe is missing. Keep roadside_linux_launcher in the mod's folder, "
                     "together with the other files from the zip.", log);
        return 1;
    }
    GameSetup setup = find_game({env("HOME"), env("STEAM"), env("PROTON")});
    if (setup.found != Found::Ok) {
        show_problem(problem(setup), log);
        return 1;
    }
    start(setup, exe, argv + (argc > 0 ? 1 : 0));
    show_problem("Could not start Proton (" + std::string(std::strerror(errno)) + "):\n" + setup.proton, log);
    return 1;
}
