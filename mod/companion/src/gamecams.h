// The game's own replay cameras as shots (README "Game cameras in the shot
// mix"): their numbers, read from the shipped GameCameras.xml. Which one is
// on screen is switched live by camswitch.h.
#pragma once
#include "carbox.h"
#include "slots.h"
#include <string>
#include <vector>

// Where a camera stands and looks at one moment. What the position is
// relative to (car, car's size, map directions) is the game's business: it
// follows from the camera on screen.
struct CamPose {
    Vec3 pos;
    double yaw = 0, pitch = 0, roll = 0, fov = 45;   // degrees
};

struct GameCam {
    int slot = 0;                // the replay camera type it belongs to (slots.h)
    bool by_size = false;        // positions follow the car's size (carbox.h), not metres
    std::vector<double> times;   // key times (s), rising; one key: it stands still
    std::vector<CamPose> keys;   // angles run on past +-180, never jump
    bool moves() const { return keys.size() > 1; }
    double secs() const { return times.back() - times.front(); }
    // Pose `t` seconds into its movement (held before the start / after the end).
    CamPose at(double t) const;
    // The same camera for a car of this size, in metres.
    GameCam fitted(const CarBox& box) const;
};

// Every camera of the 15 replay camera types in `xml`, in file order.
std::vector<GameCam> parse_game_cams(const std::string& xml);
// The same from a file; empty if it can't be read.
std::vector<GameCam> load_game_cams(const std::string& path);
