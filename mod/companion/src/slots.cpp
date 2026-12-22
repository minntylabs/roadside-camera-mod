#include "slots.h"

namespace {
const char* KEYS[SLOT_COUNT] = {
    "IDS_CameraGroupCarRelative1",  "IDS_CameraGroupCarRelative2",  "IDS_CameraGroupCarRelative3",
    "IDS_CameraGroupCarRelative4",  "IDS_CameraGroupCarRelative5",  "IDS_CameraGroupCarRelative6",
    "IDS_CameraGroupCarRelative7",  "IDS_CameraGroupCarRelative8",  "IDS_CameraGroupCarRelative9",
    "IDS_CameraGroupCarRelative10", "IDS_CameraGroupCarRelative11", "IDS_CameraGroupCarRelative12",
    "IDS_CameraGroupCarRelative13_AvoidHashCollision", "IDS_CameraGroupCarRelative14",
    "IDS_CameraGroupCarRelative15",
};
const char* NAMES[SLOT_COUNT] = {
    "Car Close", "Car Far", "Car Close Advanced", "Car Far Advanced", "Wheel",
    "Wheel Advanced", "Three Quarter View", "Roof", "Rear Facing", "Helicopter",
    "Reverse Hood", "Follow Advanced", "Slow Spin", "Side Dolly", "Pan Across",
};
// Slot 8 ("Roof", index 7) keeps the marker spot of earlier versions;
// the others sit 0.5 m apart along z (exact in float32, as the game
// stores the file's key).
const Vec3 BASE{-2124.8203125, 148.7109375, -2953.1171875};
const int BASE_SLOT = 7;
const double STEP = 0.5;
// Ahead of the car and a little to one side, about 1.3 m up. 1 cm apart
// along x: looks the same, but tells the slots apart.
const Vec3 OPENING{2.2, 1.3, 6.5};
const double OPENING_STEP = 0.01;
const double NEAR_CAR = 20.0;   // m
}  // namespace

int slot_group(int slot) { return slot + 5; }
const char* slot_key(int slot) { return KEYS[slot]; }
const char* slot_game_name(int slot) { return NAMES[slot]; }

int slot_of_game_name(const std::string& name) {
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (name == NAMES[s]) return s;
    return -1;
}

Vec3 slot_marker(int slot) { return {BASE.x, BASE.y, BASE.z + (slot - BASE_SLOT) * STEP}; }

int slot_of_marker(const Vec3& p) {
    // Written so that NaN (the game's memory is full of it) is no marker.
    if (!(std::fabs(p.x - BASE.x) <= 1e-3 && std::fabs(p.y - BASE.y) <= 1e-3 && std::isfinite(p.z))) return -1;
    double k = (p.z - BASE.z) / STEP + BASE_SLOT;
    int slot = int(std::lround(k));
    if (slot < 0 || slot >= SLOT_COUNT || std::fabs(p.z - slot_marker(slot).z) > 1e-3) return -1;
    return slot;
}

Vec3 slot_opening(int slot) { return {OPENING.x + slot * OPENING_STEP, OPENING.y, OPENING.z}; }

int slot_of_opening(const Vec3& p) {
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (norm(p - slot_opening(s)) < 1e-3) return s;
    return -1;
}

bool is_near_car(const Vec3& p) { return norm(p) < NEAR_CAR; }
