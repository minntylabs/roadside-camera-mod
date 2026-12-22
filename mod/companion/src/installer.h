// Installing / removing the Roadside Camera Mod's game files; used by the
// settings window and by install.exe.
//
// Writes the replay camera file (camfile.h: the game's own cameras,
// shipped as GameCameras.xml, with a marker camera in each slot the mod
// takes) into the game's loose file folder, and the slots' names for the
// game's menu (names.h). Other mods' files are kept and put back. The game
// reads both only at start: install while the game is closed (or restart
// it afterwards).
#pragma once
#include "slots.h"
#include <array>
#include <functional>
#include <string>

using Report = std::function<void(const std::string&)>;
// What each slot shows: "" = the game's own cameras, else the name (as
// shown in the game's menu) of the mod's camera type in that slot.
using SlotNames = std::array<std::string, SLOT_COUNT>;

struct InstallState {
    std::string game;        // game folder, "" if not found
    bool installed = false;  // the mod's camera file is in the game
};

// The game folder (found from `mod_dir`, see gamedir.h) and what is installed.
InstallState install_state(const std::string& mod_dir);
// Install / remove; progress and problems go to `say`.
bool install_mod(const std::string& game, const std::string& mod_dir, const SlotNames& slots, const Report& say);
bool uninstall_mod(const std::string& game, const Report& say);
