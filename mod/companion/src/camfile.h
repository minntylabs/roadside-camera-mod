// The replay camera file the mod installs: the game's own replay cameras
// (shipped with the mod as GameCameras.xml, copied openly from the game)
// with the cameras of each slot the mod takes replaced by that slot's
// opening camera, and its marker camera added (slots.h). Install therefore never needs the game running.
#pragma once
#include <array>
#include <string>
#include <vector>
#include "slots.h"

constexpr int SPARE_GROUP = 20;
using SlotFlags = std::array<bool, SLOT_COUNT>;

// Value of attribute `name` in `s` (its first use), "" if there is none.
std::string xml_attr(const std::string& s, const char* name);

// The <Cam> elements of a camera file, in order.
struct CamElement { int group; std::string text; };
std::vector<CamElement> cam_elements(const std::string& xml);

// Number of <Cam> elements, or -1 if the text is not a camera file.
int count_cams(const std::string& xml);

// True if `xml` holds a marker camera of this mod (any slot, any version):
// it was written by an install of this mod.
bool has_roadside_cams(const std::string& xml);

// The camera elements for `slot` (indented, CRLF line ends): the one its
// menu entry shows, and the one the mod moves (in SPARE_GROUP).
std::string opening_cam(int slot);
std::string marker_cam(int slot);

// `game` (the game's own camera file) with the cameras of every slot in
// `ours` replaced by that slot's opening camera (put where the slot's
// first camera was) and NumCams updated. The marker cameras and the
// replaced ones are in the file under SPARE_GROUP, which no menu entry shows, so that camswitch.h
// can still put them on screen. With no slot in `ours` one marker is there
// all the same: has_roadside_cams() must know every file of ours.
// Empty on error, with `err` set.
std::string build_cams(const std::string& game, const SlotFlags& ours, std::string& err);
