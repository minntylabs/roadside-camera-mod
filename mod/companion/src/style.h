// Roadside settings, kept in roadside.ini ("key = value" lines, # comments)
// next to roadside.exe: the detailed distances, heights and limits behind
// every shot (hand editing only). What a camera type shows (shot types,
// how often, zoom) is in `mix` and `customs`, set from the camera type
// playing (camtype.h, shottype.h), not saved here.
#pragma once
#include "camtype.h"
#include "shottype.h"
#include <string>
#include <vector>

// A custom shot type in the camera type playing, with how often it is used.
struct WeightedShot {
    CustomShot shot;
    double often;
};

// One of the game's replay camera types in the camera type playing.
struct GameCamChoice {
    struct View { int cam; double secs; };   // gamecams.h index, length of its movement (0: stands still)
    std::string name;
    std::vector<View> views;                 // each shot shows one of them
};

struct Style {
    double lead_secs = 3.5;     // place the camera this many seconds ahead...
    double lead_min = 50.0;     // ...but at least / at most this far (m)
    double lead_max = 150.0;
    double side = 6.0;          // m off the car's line
    double height = 1.8;        // m above the car
    double passed = 70.0;       // m behind the camera before jumping on
    double fov_min = 2.0;       // zoom limits (field of view, degrees)
    double fov_max = 70.0;
    // Short / long shots: how much shorter / longer than normal
    // (multiplies lead_* and passed).
    double short_scale = 0.6, long_scale = 1.6;
    double low_above_road = 0.5;   // Low: m above the road
    double low_side = 4.0;      // Low: m off the line
    double high_min = 10.0, high_max = 20.0;   // High: m up
    double high_side = 8.0;     // High: m off the line, outside of the bend
    double long_min = 200.0, long_max = 400.0; // Long lens: camera this far ahead (m)...
    double long_bend = 6.0;     // ...if the line stays within this of the line of sight
    double long_side = 4.0;     // Long lens: m off the line
    double handheld_sway = 0.5;    // Handheld: shake strength, slow part (ShakyCamParams Scale1)
    double handheld_jitter = 0.18; // ...and fast part (Scale2)
    double car_above_road = 0.4;   // the road is this far below the car's recorded position
    double view_rise = 0.2;     // the car is in view (roadview.h) if the line of sight stays this far above the road...
    double view_bend = 8.0;     // ...and within this of it to the side (m)...
    double view_over = 4.0;     // ...or, for high cameras, this far above it
    double shot_max = 9.0;      // s: a shot may wait at most this long for the car to reach the next bend

    ShotMix mix;                // the camera type playing (not in the file)...
    bool vary_zoom = false;     // ...built in: each shot's zoom from zoommix.h, not from `mix`...
    std::vector<WeightedShot> customs;   // ...its custom shot types
    double game_share = 0;               // ...share of the viewing time for game cameras...
    SecsRange game_secs = GAME_SECS[GAME_SHORT];   // ...how long each of their shots is...
    std::vector<GameCamChoice> game_cams;   // ...and which ones (all equally likely)
    // Does the camera type playing have handheld shots?
    bool has_handheld() const;

    // Loads `path`; returns false if it cannot be read (defaults kept).
    // Problems (unknown key, bad number) are appended to `warnings`.
    bool load(const std::string& path, std::string& warnings);
    // Writes every setting, with explanations, to `path`.
    bool save(const std::string& path) const;
};
