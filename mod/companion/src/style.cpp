#include "style.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

namespace {
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// One setting in the file. `note`: comment lines written before it
// (a group's explanation goes on its first key).
struct Field {
    const char* key;
    double Style::*value;
    const char* note;
};

const Field FIELDS[] = {
    {"lead_secs", &Style::lead_secs,
     "How far ahead of the car the camera is placed: this many seconds of\n"
     "driving, but at least lead_min and at most lead_max metres\n"
     "(Distances in metres, times in seconds, angles in degrees.)"},
    {"lead_min", &Style::lead_min, nullptr},
    {"lead_max", &Style::lead_max, nullptr},
    {"side", &Style::side,
     "Camera spot: this far to the side of the car's line (sides alternate)\n"
     "and this high above the car (camera types can make both nearer /\n"
     "further and lower / higher)."},
    {"height", &Style::height, nullptr},
    {"passed", &Style::passed,
     "Jump to the next spot once the car is this far past the camera\n"
     "(the end of each shot is the car driving away), or earlier if the car\n"
     "drives out of view, or a little later (see shot_max)."},

    {"fov_min", &Style::fov_min,
     "Zoom limits: the narrowest and widest field of view (degrees; small =\n"
     "zoomed in). How close the car looks is set per camera type."},
    {"fov_max", &Style::fov_max, nullptr},

    {"short_scale", &Style::short_scale,
     "Short and long shots start and end this many times as far from the\n"
     "camera as medium ones. How often each is used is set per camera type."},
    {"long_scale", &Style::long_scale, nullptr},

    {"low_above_road", &Style::low_above_road,
     "Low shots: this far above the road, and this far to the side of the\n"
     "car's line."},
    {"low_side", &Style::low_side, nullptr},

    {"high_min", &Style::high_min,
     "High shots: between these heights, this far to the outside of the bend."},
    {"high_max", &Style::high_max, nullptr},
    {"high_side", &Style::high_side, nullptr},

    {"long_min", &Style::long_min,
     "Long-lens shots: the camera stands between long_min and long_max\n"
     "metres ahead, as far as the road stays in view (the line the car drives\n"
     "stays within long_bend metres of a straight line to the camera),\n"
     "long_side metres off the line, at \"height\"."},
    {"long_max", &Style::long_max, nullptr},
    {"long_bend", &Style::long_bend, nullptr},
    {"long_side", &Style::long_side, nullptr},

    {"handheld_sway", &Style::handheld_sway,
     "Handheld shots: how strongly the camera shakes, as if held by hand:\n"
     "handheld_sway = slow swaying, handheld_jitter = quick jitter (the game's\n"
     "own shaky camera uses 0.3 / 0.1). Changes show at the next handheld shot."},
    {"handheld_jitter", &Style::handheld_jitter, nullptr},

    {"car_above_road", &Style::car_above_road,
     "The road is taken to be this far below the car's recorded position\n"
     "(roughly the middle of the car). Low shots and your own shot types\n"
     "measure their height from it. Make it smaller if low cameras end up\n"
     "under the road."},

    {"view_rise", &Style::view_rise,
     "Keeping the car in view: a camera spot is only used if the line of sight\n"
     "to the car stays view_rise metres above the road (rises) and leaves the\n"
     "road by at most view_bend metres to the side (bends) all through the\n"
     "shot. High cameras may look across a bend where the line of sight is\n"
     "view_over metres above the road."},
    {"view_bend", &Style::view_bend, nullptr},
    {"view_over", &Style::view_over, nullptr},

    {"shot_max", &Style::shot_max,
     "A shot goes on until just before the car drives out of view if that\n"
     "makes it no longer than this (seconds; more for long shots, less for\n"
     "short ones). Otherwise it ends as set by \"passed\"."},
};

// Settings of older versions, ignored without a warning.
// (Shot mix and zoom moved into camera types, slotconfig.h; the record
// and camera switches were dropped: both always run. low_centre: Low
// shots no longer stand where the car drives. low_height: its old default,
// saved in every file, put cameras in the ground; now low_above_road. long_dev:
// too strict now that shots end at bends; now long_bend.)
const char* RETIRED[] = {"aim_up", "aim_tau", "frame_width", "high_frame_width", "weight_roadside",
                         "weight_low", "weight_high", "weight_long", "length_short", "length_medium",
                         "length_long", "record", "camera", "low_centre", "low_height", "long_dev"};

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}
}  // namespace

bool Style::has_handheld() const {
    if (mix.handheld > 0) return true;
    for (const WeightedShot& w : customs)
        if (w.often > 0 && w.shot.shake > 0) return true;
    return false;
}

bool Style::load(const std::string& path, std::string& warnings) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        std::string k = trim(line.substr(0, eq));
        if (std::find(std::begin(RETIRED), std::end(RETIRED), k) != std::end(RETIRED)) continue;
        const Field* f = std::find_if(std::begin(FIELDS), std::end(FIELDS),
                                      [&](const Field& x) { return k == x.key; });
        if (eq == std::string::npos || f == std::end(FIELDS)) {
            warnings += "unknown setting: " + line + "\n";
            continue;
        }
        std::string v = trim(line.substr(eq + 1));
        char* end = nullptr;
        double d = std::strtod(v.c_str(), &end);
        if (v.empty() || *end) warnings += "bad number: " + line + "\n";
        else this->*(f->value) = d;
    }
    return true;
}

bool Style::save(const std::string& path) const {
    // Windows line endings: players open the file in Notepad.
    std::string out =
        "# Roadside camera settings, detailed (camera types are set in the\r\n"
        "# settings window). Edit while roadside.exe is closed; it rewrites\r\n"
        "# this file at start, adding settings new in its version.\r\n"
        "# Delete a line to use its default.\r\n";
    for (const Field& f : FIELDS) {
        if (f.note) {
            out += "\r\n";
            std::string n = f.note;
            for (size_t a = 0; a <= n.size();) {
                size_t b = n.find('\n', a);
                if (b == std::string::npos) b = n.size();
                out += "# " + n.substr(a, b - a) + "\r\n";
                a = b + 1;
            }
        }
        out += std::string(f.key) + " = " + number(this->*(f.value)) + "\r\n";
    }
    std::string tmp = path + ".tmp";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (!(o << out)) return false;
    }
    std::remove(path.c_str());
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}
