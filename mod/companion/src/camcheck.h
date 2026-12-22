// What stands at an address in the game's memory: a live replay camera, and
// which camera does it show? The live camera block is recognised while ANY
// replay camera shows: it holds two pointers to the camera on screen, a fixed
// distance apart, into the list that also has our marker cameras (layout:
// camlayout.h). Read-only.
#pragma once
#include "livecam.h"

// Its two pointers agree and its lens is readable.
bool is_camera(const GameProcess& g, uint64_t live);
// File position of the camera on screen.
bool shown_key(const GameProcess& g, uint64_t live, Vec3& key);
// Our marker cameras are in its list.
bool lists_marker(const GameProcess& g, uint64_t live);
// Slot of the mod's camera that the game has put on screen at `live` (its
// opening camera, or a marker still at its file position), or -1.
int slot_shown(const GameProcess& g, uint64_t live);
