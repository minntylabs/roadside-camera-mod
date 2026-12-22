// The game's 15 replay camera types ("slots"): menu entry n (1-15) shows
// the cameras of camera-file Group n + 4 under the text key
// IDS_CameraGroupCarRelative<n>. The menu is fixed at 15 entries, so the
// mod puts its cameras into existing slots and renames them.
//
// Each slot the mod takes gets two cameras:
// - its opening camera, the one the menu entry shows: fixed to the car and
//   aimed at it, so a pick shows the car at once, with the scenery there;
// - its marker camera (WorldSpace position, aimed at the car by the game),
//   which no menu entry shows: the mod switches to it (camswitch.h) and
//   moves it to each roadside spot. Its file position is far off the race.
// Each slot's cameras have their own positions, which tell the camera
// program which slot is playing. Older installs had only the marker camera,
// in the menu entry itself.
#pragma once
#include "vec.h"
#include <string>

constexpr int SLOT_COUNT = 15;

// Slots are numbered 0-14 here (the window shows 1-15).
int slot_group(int slot);              // camera file Group (5-19)
const char* slot_key(int slot);        // text key of the slot's name
const char* slot_game_name(int slot);  // the game's own (English) name
int slot_of_game_name(const std::string& name);   // -1: no such camera
Vec3 slot_marker(int slot);            // the slot's marker camera position
// Slot whose marker is at `p` (within 1 mm), or -1.
int slot_of_marker(const Vec3& p);
Vec3 slot_opening(int slot);           // the slot's opening camera, relative to the car
// Slot whose opening camera has the file position `p` (within 1 mm), or -1.
int slot_of_opening(const Vec3& p);
// Is a live position relative to the car (an opening camera's), not on the
// map? The game fits it to the car's size, so it is not exactly the file's.
bool is_near_car(const Vec3& p);
