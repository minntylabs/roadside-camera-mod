// Locating the Forza Horizon 6 install folder (for the installer).
#pragma once
#include <string>

// Folder containing the running exe, without a trailing slash.
std::string exe_folder();
// True if `dir` contains forzahorizon6.exe.
bool is_game_folder(const std::string& dir);
// Best guess for the game folder, or "" if not found. Tries, in order:
// `start` and its parent folders (mod unpacked inside the game folder),
// the running game, every Steam library listed in the registry, and the
// folder kept by save_game_folder in `start`.
std::string find_game_folder(const std::string& start);
// The folder the player chose with Locate game, kept in `mod_dir`\game_folder.txt.
bool save_game_folder(const std::string& mod_dir, const std::string& game);
// "" if none was kept or the game is no longer there.
std::string saved_game_folder(const std::string& mod_dir);
