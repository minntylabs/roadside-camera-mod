// roadside_linux_launcher: opens roadside.exe (a Windows program, in the same
// folder) on Linux / Steam Deck, with the Proton and the Windows files that
// Steam uses for the game, so that it joins the game's Wine session and can
// open the game process. Adds nothing to the system.
//
// Usage: roadside_linux_launcher [options for roadside.exe]
// Used by roadside.exe itself (proton.h), which gets "ok" or what went wrong
// as one line in [answer file] (Wine does not pass it our output):
//   roadside_linux_launcher --start-game [answer file]     asks Steam to start the game
//   roadside_linux_launcher --reopen-later [answer file]   starts reopen_linux.sh
// Both start a program that is on its own (detach.h), without Proton's
// settings. reopen_linux.sh then runs the first form.
// STEAM and PROTON in the environment replace the
// Steam folder and the proton script it would find.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <unistd.h>

#include "clean_env.h"
#include "detach.h"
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

// The "steam" command, else the script in Steam's own folder; "" if neither
// is there. Works whether Steam is open or closed.
std::string steam_program(const std::vector<std::string>& env_list) {
    if (env("STEAM").empty()) {
        std::string path;
        for (const std::string& e : env_list)
            if (e.rfind("PATH=", 0) == 0) path = e.substr(5);
        std::istringstream in(path);
        for (std::string dir; std::getline(in, dir, ':');) {
            std::string p = dir + "/steam";
            if (!dir.empty() && dir[0] == '/' && access(p.c_str(), X_OK) == 0 && !std::filesystem::is_directory(p)) return p;
        }
    }
    std::string script = find_game({env("HOME"), env("STEAM"), env("PROTON")}).steam + "/steam.sh";
    return access(script.c_str(), X_OK) == 0 ? script : "";
}

// Starts a program on its own. "ok", or what went wrong.
std::string start_on_its_own(const std::vector<std::string>& args, const std::vector<std::string>& env_list) {
    if (start_detached(args, env_list)) return "ok";
    return "could not start " + args[0] + " (" + std::strerror(errno) + ")";
}

std::string start_game(const std::vector<std::string>& env_list) {
    const std::string steam = steam_program(env_list);
    if (steam.empty()) return "Steam was not found";
    return start_on_its_own({steam, std::string("steam://rungameid/") + APP_ID}, env_list);
}

std::string reopen_later(const std::string& script, const std::vector<std::string>& env_list) {
    if (access(script.c_str(), F_OK) != 0) return "reopen_linux.sh is missing from the mod's folder";
    return start_on_its_own({"/bin/sh", script}, env_list);
}

// The answer goes to the terminal and, if one is given, to the file.
int answer(const std::string& text, const char* file) {
    if (file) std::ofstream(file) << text << "\n";
    std::printf("%s\n", text.c_str());
    return text == "ok" ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv) {
    std::error_code e;
    std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", e);
    std::filesystem::path dir = e ? std::filesystem::current_path(e) : self.parent_path();
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--start-game" || mode == "--reopen-later") {
        std::vector<std::string> now;
        for (char** v = environ; *v; ++v) now.push_back(*v);
        const std::vector<std::string> clean = without_proton(now);
        return answer(mode == "--start-game" ? start_game(clean) : reopen_later(dir / "reopen_linux.sh", clean),
                      argc > 2 ? argv[2] : nullptr);
    }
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
