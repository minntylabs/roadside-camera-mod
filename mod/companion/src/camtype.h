// Camera types: what one of the game's replay camera menu entries shows
// when the mod takes it over - a named selection of shot types with how
// often each appears: the built-in shot types (ShotMix) and the player's
// own custom shot types (shottype.h, by name), and the game's own cameras.
// Some camera types are built in: players can only change which game
// cameras those mix in. Players make their own in the settings window.
#pragma once
#include "slots.h"
#include <array>
#include <string>
#include <vector>

// Zoom of a shot type. ZOOM_CHANGE: the zoom keeps changing so the car
// stays the same size all through the shot (CHANGE_WIDTH m of scene across
// the picture at the car). Otherwise the zoom is set once per shot: that
// many metres across the picture at the car halfway to the camera, so the
// car grows as it comes nearer and shrinks as it drives away.
constexpr double ZOOM_CHANGE = 0;
constexpr double ZOOM_TIGHT = 6, ZOOM_MEDIUM = 9, ZOOM_WIDE = 14;
constexpr double CHANGE_WIDTH = ZOOM_MEDIUM;
// The fixed zoom nearest to `width` m (for settings files from before
// zoom per shot type).
double nearest_fixed_zoom(double width);

// The numbers of a camera type (all plain numbers, so it copies freely).
struct ShotMix {
    // How often each built-in shot type is picked (relative weights, 0 = never).
    double roadside = 3, low = 2, high = 2, long_lens = 3, handheld = 0;
    // The rest is not shown in the settings window any more (the built-in
    // camera types use it; custom shot types have their own time, zoom...).
    // How often shots are short, medium or long (relative weights).
    double time_short = 2, time_medium = 3, time_long = 2;
    double distance = 1.0;   // multiplies how far ahead / to the side the camera stands
    double height = 1.0;     // multiplies roadside and high camera heights
    // Zoom of each shot type: ZOOM_CHANGE or a fixed zoom (above).
    double zoom_roadside = ZOOM_CHANGE, zoom_low = ZOOM_CHANGE, zoom_high = ZOOM_CHANGE,
           zoom_long_lens = ZOOM_CHANGE, zoom_handheld = ZOOM_CHANGE;
};

// How often a camera type uses one of the player's custom shot types.
struct ShotWeight {
    std::string shot;   // custom shot type name
    double often = 0;   // relative weight, as ShotMix
};

// How many of the shots are game cameras, however many of them are ticked
// (gamebalance.h). Longer game camera shots so show them for more of the time.
enum GameLevel { GAME_NEVER, GAME_RARELY, GAME_SOMETIMES, GAME_OFTEN, GAME_MOSTLY, GAME_LEVELS };
constexpr double GAME_SHARE[GAME_LEVELS] = {0, 0.10, 0.25, 0.50, 0.75};
// How long each game camera shot lasts: a random time in this range.
struct SecsRange { double min, max; };   // s
enum GameLength { GAME_SHORT, GAME_MEDIUM, GAME_LONG, GAME_VERY_LONG, GAME_LENGTHS };
constexpr SecsRange GAME_SECS[GAME_LENGTHS] = {{3, 5}, {5, 8}, {8, 12}, {12, 20}};
// Which of the game's replay camera types (slots.h) are in the mix.
using GameTicks = std::array<bool, SLOT_COUNT>;
GameTicks default_game_ticks();

struct CameraType {
    std::string name;   // as shown in the game's replay camera menu
    ShotMix mix;
    std::vector<ShotWeight> shots;   // custom shot types (only those with a weight)
    // The game's own cameras in the mix: their share of the shots
    // (GAME_SHARE), how long each shot is (GAME_SECS), and which replay camera
    // types (slots.h) are ticked; length and ticks are kept at Never. Every
    // ticked one is as likely as the others.
    int game_level = GAME_NEVER;
    int game_length = GAME_SHORT;
    GameTicks game_ticks = default_game_ticks();
    bool needs_game_cams = false;   // never without game cameras (one built-in type)
    // Puts a level and ticks that such a type can't have back to its defaults.
    void check_game_cams();
    bool builtin = false;
    double often(const std::string& shot) const;   // 0 if not listed
    void set_often(const std::string& shot, double w);
};

// The built-in camera types as shipped. The player's game camera choices
// for them are in SlotConfig::builtin.
const std::vector<CameraType>& builtin_types();
