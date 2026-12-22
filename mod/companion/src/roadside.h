// Roadside camera: the marker camera is placed ahead of the car along the
// newest race line (spots.h / shotplan.h pick each shot: roadside, low,
// high, long lens, the player's own shot types or one of the game's
// own cameras, camswitch.h), zoomed per shot; once the car has
// passed it cuts to the next shot. The game aims the camera at
// the car (the camera file's TargetCar aim). The car's place comes from the replay clock: race
// time -> point on the race line. Outside that race nothing is written.
#pragma once
#include "camswitch.h"
#include "livecam.h"
#include "spots.h"
#include "style.h"
#include <memory>

// Field of view that keeps `width` m of scene across the picture at the car.
double zoom_fov(Vec3 cam, Vec3 car, double width, const Style& s);

// One step of camera control; call once per game frame.
class Roadside {
public:
    Roadside(const LiveCamera& cam, CamSwitch& game, const Style& s) : cam_(cam), game_(game), s_(s) {}
    // The race line (kept by the caller), or nullptr: then nothing is written.
    // The spot the camera stands at stays ours: a reload must not lose it.
    void set_path(const RacePath* line);
    // Moves the camera for race time `t` (s); `now`: wall clock (s).
    // False if `t` is outside the race line (nothing written).
    bool tick(double now, double t);
    // After a cut (camera type picked again) the game resets the camera:
    // put back the current shot, unless race time `t` is outside the line.
    void restore(double t);
    // Is the live camera at `p` still ours (at the spot we last wrote, or
    // showing the game camera we chose)?
    bool owns(const Vec3& p) const {
        return game_.showing_game() ? game_.still_showing() : have_spot_ && norm(p - spot_) < 1e-3;
    }
    // Start over without a spot (a new camera object; the game left the
    // camera at its marker).
    void forget();
    // The current shot (valid once jumps() > 0).
    const Shot& shot() const { return shot_; }
    // Last car position and progress along the line (from tick()).
    Vec3 car() const { return car_; }
    double progress() const { return progress_; }
    int jumps() const { return jumps_; }

private:
    void show_shot();   // puts shot_ on screen
    const LiveCamera& cam_;
    CamSwitch& game_;
    const Style& s_;
    std::unique_ptr<PathSpots> spots_;
    Shot shot_;
    Vec3 spot_{}, car_{};
    double progress_ = 0;
    double shot_time_ = 0;   // s of race time into this shot
    double shot_start_ = 0;  // race time it began
    double fixed_fov_ = 0;   // this shot's fixed zoom; 0: the zoom changes with distance
    bool have_spot_ = false;
    int jumps_ = 0;
};
