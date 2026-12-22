// Where the game keeps the camera on screen and its list of cameras
// (README "Game cameras in the shot mix").
#pragma once
#include <cstdint>

namespace camlayout {
// Relative to the live position (livecam.h).
const int64_t CURRENT = -0x20;       // pointer: the camera on screen, in the list
const int64_t CURRENT_ANIM = 0x1a8;  // pointer: the same + ANIM
const int64_t CHOSEN = 0x500;        // int32: list index of the player's choice; our switching doesn't change it
// The list.
const int64_t ELEMENT = 0x780, ANIM = 0x150;
const int64_t KEYS = 0x20;           // pointer in an element: its first key
const int64_t SHAKE = 0xf8;          // in an element: its shake record (shake.h)
const int REACH = 400;               // elements looked at either side of a known one
}  // namespace camlayout
