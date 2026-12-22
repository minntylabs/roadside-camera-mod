// Locating the Forza Horizon 6 install folder (for the installer).
#pragma once
#include <string>

// Folder containing the running exe, without a trailing slash.
std::string exe_folder();
// True if `dir` contains forzahorizon6.exe.
bool is_game_folder(const std::string& dir);
// Best guess for the game folder, or "" if not found. Tries, in order:
// `start` and its parent folders (mod unpacked inside the game folder),
// the running game, and every Steam library listed in the registry.
std::string find_game_folder(const std::string& start);
