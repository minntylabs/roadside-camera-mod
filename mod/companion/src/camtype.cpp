#include "camtype.h"
#include <cmath>

namespace {
CameraType make(const char* name, ShotMix m) {
    CameraType t;
    t.name = name;
    t.mix = m;
    t.mix.handheld = 1;   // Rarely, in all of them
    t.builtin = true;
    return t;
}

std::vector<CameraType> make_builtins() {
    std::vector<CameraType> out;
    ShotMix m;   // the planner's normal mix, plus the game's cameras
    out.push_back(make("Roadside and game cameras", m));
    out.back().needs_game_cams = true;
    out.back().game_level = GAME_SOMETIMES;

    // Random: every shot type, the planner's normal mix
    out.push_back(make("Roadside Random", m));

    m = ShotMix{};   // Lower: mostly low shots and low roadside spots
    m.roadside = 2, m.low = 3, m.high = 0, m.long_lens = 2;
    m.height = 0.6;
    out.push_back(make("Roadside Lower Mix", m));

    m = ShotMix{};   // Higher: mostly high shots and raised roadside spots
    m.roadside = 2, m.low = 0, m.high = 3, m.long_lens = 1;
    m.height = 1.8;
    out.push_back(make("Roadside Higher Mix", m));

    m = ShotMix{};   // Further: cameras further away, long lenses, longer shots
    m.roadside = 3, m.low = 1, m.high = 2, m.long_lens = 3;
    m.time_short = 1, m.time_medium = 3, m.time_long = 3;
    m.distance = 1.6;
    out.push_back(make("Roadside Further Mix", m));

    m = ShotMix{};   // Nearer: close to the road, no long lens, quicker shots
    m.roadside = 3, m.low = 2, m.high = 1, m.long_lens = 0;
    m.time_short = 3, m.time_medium = 3, m.time_long = 1;
    m.distance = 0.6;
    out.push_back(make("Roadside Nearer Mix", m));
    return out;
}
}  // namespace

GameTicks default_game_ticks() {
    GameTicks on{};
    for (const char* name : {"Car Close", "Car Far", "Car Close Advanced", "Car Far Advanced", "Wheel",
                             "Wheel Advanced", "Three Quarter View", "Roof"})
        on[slot_of_game_name(name)] = true;
    return on;
}

void CameraType::check_game_cams() {
    if (!needs_game_cams) return;
    if (game_level == GAME_NEVER) game_level = GAME_SOMETIMES;
    if (game_ticks == GameTicks{}) game_ticks = default_game_ticks();
}

double nearest_fixed_zoom(double width) {
    double best = ZOOM_MEDIUM;
    for (double z : {ZOOM_TIGHT, ZOOM_MEDIUM, ZOOM_WIDE})
        if (std::fabs(width - z) < std::fabs(width - best)) best = z;
    return best;
}

const std::vector<CameraType>& builtin_types() {
    static const std::vector<CameraType> types = make_builtins();
    return types;
}

double CameraType::often(const std::string& shot) const {
    for (const ShotWeight& w : shots)
        if (w.shot == shot) return w.often;
    return 0;
}

void CameraType::set_often(const std::string& shot, double w) {
    for (size_t i = 0; i < shots.size(); ++i)
        if (shots[i].shot == shot) {
            if (w > 0) shots[i].often = w;
            else shots.erase(shots.begin() + i);
            return;
        }
    if (w > 0) shots.push_back({shot, w});
}
