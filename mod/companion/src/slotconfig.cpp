#include "slotconfig.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {
// Slot value: the game's own camera. Compared exactly, so a camera type
// can't have this name, but "Game" is fine.
const char* GAME = "game";

struct MixField { const char* key; double ShotMix::*value; };
const MixField MIX_FIELDS[] = {
    {"roadside", &ShotMix::roadside},       {"low", &ShotMix::low},
    {"high", &ShotMix::high},               {"long_lens", &ShotMix::long_lens},
    {"handheld", &ShotMix::handheld},       {"time_short", &ShotMix::time_short},
    {"time_medium", &ShotMix::time_medium}, {"time_long", &ShotMix::time_long},
    {"distance", &ShotMix::distance},       {"height", &ShotMix::height},
    {"zoom_roadside", &ShotMix::zoom_roadside}, {"zoom_low", &ShotMix::zoom_low},
    {"zoom_high", &ShotMix::zoom_high},         {"zoom_long_lens", &ShotMix::zoom_long_lens},
    {"zoom_handheld", &ShotMix::zoom_handheld},
};
double ShotMix::*const ZOOMS[] = {&ShotMix::zoom_roadside, &ShotMix::zoom_low, &ShotMix::zoom_high,
                                  &ShotMix::zoom_long_lens, &ShotMix::zoom_handheld};

// Zoom keys of files written before zoom per shot type: one width for all
// shots, one for High shots, and whether the zoom followed the car.
struct OldZoom {
    bool seen = false;
    double width = ZOOM_MEDIUM, high_width = ZOOM_TIGHT, keep_size = 1;
    bool read(const std::string& k, double v) {
        if (k == "frame_width") width = v;
        else if (k == "high_frame_width") high_width = v;
        else if (k == "keep_size") keep_size = v;
        else return false;
        return seen = true;
    }
    // Sets the zooms the file didn't give in the new way (`given`).
    void apply(ShotMix& m, const std::vector<double ShotMix::*>& given) const {
        if (!seen) return;
        for (double ShotMix::*z : ZOOMS) {
            if (std::find(given.begin(), given.end(), z) != given.end()) continue;
            double w = z == &ShotMix::zoom_high ? high_width : width;
            m.*z = keep_size ? ZOOM_CHANGE : nearest_fixed_zoom(w);
        }
    }
};

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}
// How a type's game cameras are written: named like the window's controls.
const char* LEVEL_KEY = "include_game_cameras";
const char* LENGTH_KEY = "game_camera_length";
const char* TICKS_KEY = "game_cameras_to_include";
const char* LEVEL_NAMES[GAME_LEVELS] = {"never", "rarely", "sometimes", "often", "mostly"};
const char* LENGTH_NAMES[GAME_LENGTHS] = {"short", "medium", "long", "very long"};
const char* NO_TICKS = "none";

// Which of `names` `v` is; false, and `value` stays, if none.
template <int N>
bool read_word(const std::string& v, const char* (&names)[N], int& value) {
    for (int k = 0; k < N; ++k)
        if (v == names[k]) return value = k, true;
    return false;
}

// "Car Close, Roof" or "none"; false if any name is unknown (the known
// ones still count).
bool read_ticks(const std::string& v, GameTicks& ticks) {
    ticks = GameTicks{};
    if (v == NO_TICKS) return true;
    bool ok = true;
    std::stringstream names(v);
    std::string name;
    while (std::getline(names, name, ',')) {
        int s = slot_of_game_name(trim(name));
        if (s >= 0) ticks[s] = true;
        else ok = false;
    }
    return ok;
}

std::string write_level(const CameraType& t) {
    return std::string(LEVEL_KEY) + " = " + LEVEL_NAMES[t.game_level] + "\r\n";
}

std::string write_length(const CameraType& t) {
    return std::string(LENGTH_KEY) + " = " + LENGTH_NAMES[t.game_length] + "\r\n";
}

std::string write_ticks(const CameraType& t) {
    std::string names;
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (t.game_ticks[s]) names += (names.empty() ? "" : ", ") + std::string(slot_game_name(s));
    return std::string(TICKS_KEY) + " = " + (names.empty() ? NO_TICKS : names) + "\r\n";
}

// The game camera keys of one camera type's section. Older files had
// "game_cameras = 0/1" and a "game_camera = how often, name" for each
// camera; they become a level and ticks at the end of the section.
class GameKeys {
public:
    // False if `k` is another key or `v` is no use.
    bool read(CameraType& t, const std::string& k, const std::string& v) {
        if (k == LEVEL_KEY) return new_ = true, read_word(v, LEVEL_NAMES, t.game_level);
        if (k == LENGTH_KEY) return read_word(v, LENGTH_NAMES, t.game_length);
        if (k == TICKS_KEY) return new_ = true, read_ticks(v, t.game_ticks);
        if (k == "game_cameras") return old_ = true, on_ = std::atof(v.c_str()) != 0, true;
        if (k != "game_camera") return false;
        size_t comma = v.find(',');
        int s = comma == std::string::npos ? -1 : slot_of_game_name(trim(v.substr(comma + 1)));
        if (s < 0) return false;
        old_ = chosen_ = true;
        often_[s] = std::atof(v.c_str());
        return true;
    }
    // End of the section about `t`.
    void finish(CameraType& t) {
        if (old_ && !new_) convert(t);
        t.check_game_cams();
        *this = GameKeys();
    }

private:
    void convert(CameraType& t) const {
        t.game_level = on_ ? GAME_SOMETIMES : GAME_NEVER;
        if (!chosen_) return;   // nothing chosen: the default ticks
        // "Roadside and game cameras" had only changes from how it came:
        // these cameras on (Roof and Helicopter less often than the rest).
        GameTicks was{};
        if (t.needs_game_cams) {
            was = default_game_ticks();
            was[slot_of_game_name("Helicopter")] = true;
        }
        bool as_it_came = t.needs_game_cams;
        for (int s = 0; s < SLOT_COUNT; ++s) {
            double came = !was[s] ? 0 : s < slot_of_game_name("Roof") ? 2 : 1;
            as_it_came = as_it_came && (often_[s] < 0 || often_[s] == came);
        }
        if (as_it_came) return;
        for (int s = 0; s < SLOT_COUNT; ++s) t.game_ticks[s] = often_[s] < 0 ? was[s] : often_[s] > 0;
    }
    bool old_ = false, new_ = false, on_ = false, chosen_ = false;
    std::array<double, SLOT_COUNT> often_ = [] {
        std::array<double, SLOT_COUNT> a;
        a.fill(-1);   // not in the file
        return a;
    }();
};
}  // namespace

SlotConfig SlotConfig::defaults() {
    SlotConfig c;
    for (size_t k = 0; k < c.builtin.size() && k < c.slot.size(); ++k) c.slot[k] = c.builtin[k].name;
    return c;
}

const CameraType* SlotConfig::find(const std::string& name) const {
    for (const auto* types : {&builtin, &custom})
        for (const CameraType& t : *types)
            if (t.name == name) return &t;
    return nullptr;
}

CameraType* SlotConfig::find(const std::string& name) {
    return const_cast<CameraType*>(static_cast<const SlotConfig*>(this)->find(name));
}

std::vector<const CameraType*> SlotConfig::all() const {
    std::vector<const CameraType*> out;
    for (const CameraType& t : builtin) out.push_back(&t);
    for (const CameraType& t : custom) out.push_back(&t);
    return out;
}

const CameraType* SlotConfig::type_in(int s) const {
    return s >= 0 && s < SLOT_COUNT && !slot[s].empty() ? find(slot[s]) : nullptr;
}

bool SlotConfig::in_slot(const std::string& name) const {
    for (const std::string& s : slot)
        if (s == name) return true;
    return false;
}

SlotNames SlotConfig::names() const {
    SlotNames n;
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (type_in(s)) n[s] = slot[s];
    return n;
}

bool SlotConfig::rename(const std::string& from, const std::string& to) {
    for (CameraType& t : custom) {
        if (t.name != from) continue;
        t.name = to;
        for (std::string& s : slot)
            if (s == from) s = to;
        return true;
    }
    return false;
}

bool SlotConfig::remove(const std::string& name) {
    for (size_t i = 0; i < custom.size(); ++i) {
        if (custom[i].name != name) continue;
        custom.erase(custom.begin() + i);
        for (std::string& s : slot)
            if (s == name) s.clear();
        return true;
    }
    return false;
}

std::string SlotConfig::type_name_problem(const std::string& name) {
    if (name == GAME) return std::string("The name \"") + GAME + "\" is reserved for the game's own cameras. Choose another name.";
    return name_problem(name, "camera type");
}

std::string SlotConfig::unused_name(const std::string& base) const {
    return ::unused_name(base, [this](const std::string& n) { return n == GAME || find(n); });
}

const CustomShot* SlotConfig::find_shot(const std::string& name) const {
    for (const CustomShot& s : shots)
        if (s.name == name) return &s;
    return nullptr;
}

bool SlotConfig::rename_shot(const std::string& from, const std::string& to) {
    for (CustomShot& s : shots) {
        if (s.name != from) continue;
        s.name = to;
        for (CameraType& t : custom)
            for (ShotWeight& w : t.shots)
                if (w.shot == from) w.shot = to;
        return true;
    }
    return false;
}

bool SlotConfig::remove_shot(const std::string& name) {
    for (size_t i = 0; i < shots.size(); ++i) {
        if (shots[i].name != name) continue;
        shots.erase(shots.begin() + i);
        for (CameraType& t : custom) t.set_often(name, 0);
        return true;
    }
    return false;
}

std::string SlotConfig::unused_shot_name(const std::string& base) const {
    return ::unused_name(base, [this](const std::string& n) { return find_shot(n) || is_builtin_shot_name(n); });
}

bool SlotConfig::load(const std::string& path, std::string& warnings) {
    std::ifstream in(path);
    if (!in) return false;
    SlotConfig c;
    enum { None, Slots, BuiltinType, Type, ShotType } section = None;
    CameraType* builtin_type = nullptr;   // the one this [built-in type] section is about
    OldZoom old;
    std::vector<double ShotMix::*> given;   // fields this type's section sets
    GameKeys game;
    auto end_type = [&] {
        if (section == Type) old.apply(c.custom.back().mix, given), game.finish(c.custom.back());
        if (section == BuiltinType && builtin_type) game.finish(*builtin_type);
        old = OldZoom{}, given.clear();
    };
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line.substr(0, line.find('#')));
        if (line.empty()) continue;
        if (line == "[slots]") { end_type(), section = Slots; continue; }
        if (line == "[built-in type]") { end_type(), section = BuiltinType, builtin_type = nullptr; continue; }
        if (line == "[camera type]") { end_type(), section = Type, c.custom.push_back(CameraType{}); continue; }
        if (line == "[shot type]") { end_type(), section = ShotType, c.shots.push_back(CustomShot{}); continue; }
        size_t eq = line.find('=');
        std::string k = trim(line.substr(0, eq)), v = eq == std::string::npos ? "" : trim(line.substr(eq + 1));
        if (eq == std::string::npos || section == None) { warnings += "cameras.ini: ignored: " + line + "\n"; continue; }
        if (section == Slots) {
            int n = std::atoi(k.c_str());
            if (n < 1 || n > SLOT_COUNT) { warnings += "cameras.ini: no such slot: " + line + "\n"; continue; }
            c.slot[n - 1] = v == GAME ? "" : v;
            continue;
        }
        if (section == BuiltinType) {
            bool ok = false;
            if (k == "name") {
                end_type(), builtin_type = nullptr;
                for (CameraType& t : c.builtin)
                    if (t.name == v) builtin_type = &t, ok = true;
            } else ok = builtin_type && game.read(*builtin_type, k, v);
            if (!ok) warnings += "cameras.ini: ignored: " + line + "\n";
            continue;
        }
        if (section == ShotType) {
            if (!read_shot_key(c.shots.back(), k, v)) warnings += "cameras.ini: ignored: " + line + "\n";
            continue;
        }
        CameraType& t = c.custom.back();
        if (k == "name") { t.name = v; continue; }
        if (k == "custom_shot") {   // "how often, shot type name"
            size_t comma = v.find(',');
            double w = std::atof(v.substr(0, comma).c_str());
            if (comma != std::string::npos && w > 0) t.set_often(trim(v.substr(comma + 1)), w);
            else warnings += "cameras.ini: ignored: " + line + "\n";
            continue;
        }
        if (game.read(t, k, v)) continue;
        const MixField* f = nullptr;
        for (const MixField& m : MIX_FIELDS)
            if (k == m.key) f = &m;
        char* end = nullptr;
        double d = std::strtod(v.c_str(), &end);
        bool ok = !v.empty() && !*end;
        if (ok && f) t.mix.*(f->value) = d, given.push_back(f->value);
        else if (!ok || !old.read(k, d)) warnings += "cameras.ini: ignored: " + line + "\n";
    }
    end_type();
    // Drop unusable or duplicate shot types and camera types, then the
    // shot types and slots naming unknown ones.
    SlotConfig check;
    for (CustomShot& s : c.shots) {
        if (!name_problem(s.name, "shot type").empty() || check.find_shot(s.name) || is_builtin_shot_name(s.name)) {
            warnings += "cameras.ini: shot type \"" + s.name + "\" skipped (missing, repeated or unusable name)\n";
            continue;
        }
        check.shots.push_back(s);
    }
    c.shots = check.shots;
    for (CameraType& t : c.custom) {
        for (const ShotWeight& w : std::vector<ShotWeight>(t.shots))
            if (!c.find_shot(w.shot)) {
                warnings += "cameras.ini: camera type \"" + t.name + "\": no shot type \"" + w.shot + "\"\n";
                t.set_often(w.shot, 0);
            }
        if (t.name == GAME) {   // possible in earlier versions; its slots already read as the game's own
            t.name = c.unused_name(GAME);
            warnings += std::string("cameras.ini: camera type \"") + GAME + "\" is now called \"" + t.name + "\"\n";
        }
        if (!type_name_problem(t.name).empty() || check.find(t.name)) {
            warnings += "cameras.ini: camera type \"" + t.name + "\" skipped (missing, repeated or unusable name)\n";
            continue;
        }
        check.custom.push_back(t);
    }
    c.custom = check.custom;
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (!c.slot[s].empty() && !c.find(c.slot[s])) {
            warnings += "cameras.ini: slot " + std::to_string(s + 1) + ": no camera type \"" + c.slot[s] +
                        "\": the game's own camera is used\n";
            c.slot[s].clear();
        }
    *this = c;
    return true;
}

bool SlotConfig::save(const std::string& path) const {
    // Windows line endings: players open the file in Notepad.
    const char* NL = "\r\n";
    std::string out =
        "# Roadside Camera Mod: what each of the game's replay camera types shows,\r\n"
        "# and your own camera types and shot types. The settings window (roadside.exe) rewrites\r\n"
        "# this file; edit it only while roadside.exe is closed.\r\n\r\n"
        "# SLOTS: a camera type name, or \"game\" for the game's own camera\r\n"
        "# (its normal name is in the comment).\r\n[slots]\r\n";
    for (int s = 0; s < SLOT_COUNT; ++s)
        out += std::to_string(s + 1) + " = " + (slot[s].empty() ? GAME : slot[s]) + "   # " + slot_game_name(s) + NL;
    // Before the other sections: versions without this one then only warn.
    out += "\r\n# BUILT-IN CAMERA TYPES: your changes to how they mix in the game's own\r\n"
           "# cameras, one [built-in type] section each (none = as they come).\r\n"
           "# include_game_cameras: never, rarely (10% of the viewing time), sometimes\r\n"
           "# (25%), often (50%) or mostly (75%). game_camera_length: how long each of their\r\n"
           "# shots lasts, short (3-5 s), medium (5-8 s), long (8-12 s) or very long (12-20 s).\r\n"
           "# game_cameras_to_include: the game's names for them (see SLOTS) with commas\r\n"
           "# between, or none.\r\n";
    for (const CameraType& shipped : builtin_types()) {
        const CameraType& t = *find(shipped.name);
        std::string changes = t.game_level != shipped.game_level ? write_level(t) : "";
        if (t.game_length != shipped.game_length) changes += write_length(t);
        if (t.game_ticks != shipped.game_ticks) changes += write_ticks(t);
        if (!changes.empty()) out += std::string(NL) + "[built-in type]" + NL + "name = " + shipped.name + NL + changes;
    }
    out += "\r\n# YOUR SHOT TYPES, one [shot type] section each.\r\n";
    out += SHOT_KEYS_HELP;
    for (const CustomShot& s : shots) out += std::string(NL) + "[shot type]" + NL + write_shot(s);
    out += "\r\n# YOUR CAMERA TYPES, one [camera type] section each.\r\n"
           "# Built-in shot types (roadside ... handheld), how often: 0 = never,\r\n"
           "# 1 = rarely, 2 = sometimes, 3 = often. custom_shot = how often, name of\r\n"
           "# one of your shot types. The rest (shot times, distance, height, zoom of\r\n"
           "# each built-in shot type) is not in the settings window: it only changes\r\n"
           "# the built-in shot types. time_*: how often built-in shots are short /\r\n"
           "# medium / long. distance, height: multiply the normal distance / height.\r\n"
           "# zoom_*: 0 = Change With Distance (the car stays the same size all\r\n"
           "# through the shot), 6 = Tight Zoom, 9 = Medium Zoom, 14 = Wide Shot.\r\n"
           "# include_game_cameras, game_camera_length, game_cameras_to_include: as for the\r\n"
           "# built-in types.\r\n";
    for (const CameraType& t : custom) {
        out += std::string(NL) + "[camera type]" + NL + "name = " + t.name + NL;
        for (const MixField& f : MIX_FIELDS) out += std::string(f.key) + " = " + number(t.mix.*(f.value)) + NL;
        for (const ShotWeight& w : t.shots) out += "custom_shot = " + number(w.often) + ", " + w.shot + NL;
        out += write_level(t) + write_length(t) + write_ticks(t);
    }
    std::string tmp = path + ".tmp";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (!(o << out)) return false;
    }
    std::remove(path.c_str());
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}
