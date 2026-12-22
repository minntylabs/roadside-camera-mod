// Custom shot types: shots the player designs (name, side and distance
// from the racing line, heights, zoom, shot time, when the car passes the
// camera, handheld shake, where on the track). Camera types mix them with
// the built-in shot types (camtype.h), each with "how often".
// How far ahead the camera stands is not a setting: it follows from the
// shot time and when the car passes, using the car's real speed along the
// race line (shotplan.h).
#pragma once
#include "camtype.h"
#include <string>

// Camera heights a custom shot type can use: metre ranges above the road.
constexpr int HEIGHT_RANGES = 10;
struct HeightRange { double lo, hi; const char* label; };
extern const HeightRange HEIGHTS[HEIGHT_RANGES];

// Least distance (m) from the line the car drove to any roadside camera,
// built-in or custom: the car must not drive through it.
constexpr double MIN_OFFSET = 1;

struct CustomShot {
    // Side of the racing line, as seen from the camera looking back down
    // the track at the approaching car.
    enum Side { Left, Right, Random };
    // When the car passes the camera: early / middle / late in the shot
    // (how much of it is the car coming nearer vs driving away), or never
    // (still coming nearer when the shot ends).
    enum Pass { Early, Middle, Late, Never };
    enum Where { Anywhere, Straights, Bends };

    std::string name;
    Side side = Random;
    double offset = 6;            // m from the racing line (at least MIN_OFFSET)
    unsigned heights = 1u << 2;   // ticked HEIGHTS (bit k = range k); default 1-2 m
    double zoom = ZOOM_CHANGE;    // camtype.h ZOOM_*
    double secs = 6;              // shot time
    Pass pass = Middle;
    Where where = Anywhere;
    double shake = 0;             // handheld shake strength (0 = off, 1 = normal)
};

// Share of the shot time before the car passes the camera.
double pass_fraction(CustomShot::Pass p);

// cameras.ini: sets one "key = value" line of a [shot type] section
// (false if the key or value is unknown); all lines of `s` (CRLF ends),
// "name" first.
bool read_shot_key(CustomShot& s, const std::string& key, const std::string& value);
std::string write_shot(const CustomShot& s);
// Comment lines explaining write_shot()'s keys.
extern const char* SHOT_KEYS_HELP;

// Built-in shot type names (shown in camera types; custom shot types
// can't use them).
bool is_builtin_shot_name(const std::string& name);

// Longest name of a camera type or shot type (characters).
constexpr size_t MAX_NAME = 24;
// Why `name` can't be used ("" if it can): empty, too long, or characters
// the settings file can't keep. `what`: "camera type" / "shot type".
std::string name_problem(const std::string& name, const char* what);
// A free name based on `base`: `base` itself if free, else "base 2",
// "base 3"... (a number already ending `base` is replaced).
template <class Taken> std::string unused_name(const std::string& base, Taken taken) {
    std::string stem = base;
    size_t digits = stem.find_last_not_of("0123456789");   // "Mix 2" -> "Mix 3", not "Mix 2 2"
    if (digits != std::string::npos && digits + 1 < stem.size() && stem[digits] == ' ') stem.erase(digits);
    stem = stem.substr(0, MAX_NAME - 3);
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    if (!stem.empty() && !taken(stem)) return stem;
    for (int n = 2;; ++n) {
        std::string name = stem + " " + std::to_string(n);
        if (!taken(name)) return name;
    }
}
