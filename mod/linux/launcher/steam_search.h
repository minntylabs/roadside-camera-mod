// Finds the game in Steam's folders and the Proton it runs with. Only reads
// files, so it can be tested on made-up folders (tests/linux_test.sh).
#pragma once
#include <string>
#include <vector>

extern const char* const APP_ID;   // Forza Horizon 6 on Steam

enum class Found {
    Ok,
    // From here on, the later ones got further: with several Steam folders,
    // the furthest is the one worth telling the player about.
    NoSteam,
    SealedSteam,    // only a Flatpak or Snap Steam
    NoGame,
    NeverStarted,   // Steam has not set up a Proton folder for the game yet
    NoProton,       // the Proton it last ran with is gone
};

struct GameSetup {
    Found found = Found::NoSteam;
    std::string steam;         // Steam's own folder
    std::string compat_data;   // the game's Proton folder (holds its Windows files)
    std::string proton;        // the "proton" script; with NoProton: where it should be
};

struct SearchOptions {
    std::string home;
    std::string steam;    // look only in this Steam folder ("": the usual places)
    std::string proton;   // use this proton script ("": the one the game uses)
};

GameSetup find_game(const SearchOptions& options);

// Steam's game folders ("libraries") named in the text of libraryfolders.vdf.
std::vector<std::string> library_paths(const std::string& vdf);

// Proton folders named in the text of a compatdata config_info file.
std::vector<std::string> proton_folders(const std::string& config_info);
