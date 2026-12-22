// The car's real driving line (logged from telemetry while racing), and
// where the replayed car is along it (port of tools/camera/racepath.py).
// Distances along the line ("progress") are metres from its start.
// File: optional "# clock <offset>" line (game clock minus race time,
// gameclock.h) and "# car <n>" line (the game's number of the car), then one "x y z [race_time]" line per logged point.
#pragma once
#include "vec.h"
#include <string>
#include <vector>

class RacePath {
public:
    // Loads a path file: one "x y z" line per logged point. False if the
    // file can't be read or has fewer than two usable points.
    bool load(const std::string& file);
    // `times`: race time of each point (rising), or empty if unknown.
    bool build(const std::vector<Vec3>& points, const std::vector<double>& times = {});

    // Race time and clock offset known (lines from older versions lack them)?
    bool timed() const { return !times_.empty() && have_offset_; }
    double clock_offset() const { return offset_; }
    void set_clock_offset(double o) { offset_ = o, have_offset_ = true; }
    // Race time of the first and last logged point (0 if not known).
    double start_time() const { return times_.empty() ? 0.0 : times_.front(); }
    double end_time() const { return times_.empty() ? 0.0 : times_.back(); }
    // The game's number of the car driven; 0: not known (older lines).
    int car() const { return car_; }
    // Where the car was at race time `t`: progress along the line and
    // position. False outside the recorded race (or if not timed()).
    bool at_time(double t, double& progress, Vec3& pos) const;
    // Is this the same drive as `other` (e.g. its replay)? True if the car
    // was at the same place at the same race time wherever both were
    // recorded; the same road driven again has other times. Needs race
    // times on both, not the clock offset.
    bool same_drive(const RacePath& other) const;
    // For the same drive: was this recorded from `other`'s start to its end?
    bool spans(const RacePath& other) const;

    double length() const { return length_; }
    const std::string& name() const { return name_; }
    Vec3 point(double s) const { return pts_[index(s)]; }
    // Unit direction of travel on the ground at progress `s`.
    Vec3 direction(double s) const { return dirs_[index(s)]; }
    // Signed heading change (radians) from s - span to s + span; positive
    // = the line bends towards right_of(direction).
    double turn(double s, double span = 40.0) const;
    // Progress of the path point nearest `p` within [lo, hi], and its distance.
    void nearest(const Vec3& p, double lo, double hi, double& s, double& dist) const;

    static Vec3 right_of(Vec3 d) { return {d.z, 0.0, -d.x}; }

private:
    size_t index(double s) const;
    std::vector<Vec3> pts_, dirs_;    // resampled every STEP metres
    std::vector<Vec3> raw_;           // logged points (timed lines only)...
    std::vector<double> times_, raw_s_;   // ...their race time and progress
    double offset_ = 0;
    bool have_offset_ = false;
    int car_ = 0;
    double length_ = 0;
    std::string name_;
};
