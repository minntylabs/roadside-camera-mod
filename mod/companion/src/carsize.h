// Learns the size of the car in the replay (carbox.h) from the opening
// camera, which the game itself has fitted to the car, and decides when that
// can be believed. No game access: the director passes in what it sees.
//
// Two things can go wrong:
// - Just after a pick the live position is still the last camera's for a
//   moment. Only a position that fits a car, and stays the same for
//   STEADY_SECS, counts.
// - A replay that opens on one of the mod's camera types can show the
//   opening camera fitted to the car of the previous replay, until another
//   camera is picked. The same size as last time on another car is therefore
//   not believed, unless the player came from another camera.
// The last size is remembered as long as this object lives.
#pragma once
#include "carbox.h"
#include <cstdint>
#include <map>
#include <string>

class CarSize {
public:
    // The size of the car on screen, or nullptr: not known.
    const CarBox* box() const { return known_ ? &box_ : nullptr; }

    // The race line in use and its car number (0: not known). Another car
    // makes the size unknown again.
    void set_line(const std::string& name, int car);
    // A live camera showing one of the mod's has been found.
    void new_camera();
    // The player is driving: whatever was on screen before is another replay.
    void driving() { others_.clear(); }
    // The live camera object `cam` shows a camera that is not the mod's.
    void saw_other(uint64_t cam, double now) { others_.emplace(cam, Seen{now, now}).first->second.last = now; }
    // The live camera object `cam` is on the opening camera with file position
    // `key`; `p`: its live position. Call every step while it is. True: don't
    // write to the camera yet, the size is still being read (WAIT_SECS at most).
    bool on_opening(uint64_t cam, double now, const Vec3& p, const Vec3& key);
    // The opening camera is not on screen (any more).
    void left_opening() { looking_ = done_ = false; }
    // The replay is that of the race line, so the size belongs to its car.
    void following() { if (known_) last_car_ = car_; }

private:
    void take(const CarBox& b, bool picked);
    CarBox box_, last_;             // last_: the last size believed...
    bool known_ = false, have_last_ = false;
    int car_ = 0;                   // the race line's car
    int last_car_ = 0;              // ...and its car (0: not known)
    std::string line_;
    struct Seen { double first, last; };
    std::map<uint64_t, Seen> others_;     // live cameras seen showing another camera
    bool looking_ = false, done_ = false; // reading the opening camera now; finished with it
    double since_ = 0;              // when that began
    Vec3 at_{};                     // the position being checked for steadiness...
    double at_since_ = -1;          // ...since when (-1: none yet)
};
