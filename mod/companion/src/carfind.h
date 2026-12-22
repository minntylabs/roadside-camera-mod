// Finds the replayed car's position in memory with no route to compare to
// (port of tools/mem/rayfind.py). A TargetCar camera always points at the
// car, so the car lies on the live camera's forward ray: a full scan keeps
// float64 triples near the ray, then a few samples keep those that stay on
// the moving ray and really move (scenery drops out). Read-only.
// Needs the replay PLAYING with a TargetCar marker camera showing.
#pragma once
#include "livecam.h"
#include <vector>

class CarFinder {
public:
    explicit CarFinder(const LiveCamera& cam) : cam_(cam) {}
    // Addresses of the car-position copies; empty if none found.
    std::vector<uint64_t> find(double secs = 6.0);
    // Median of the copies' current positions (robust to a stray copy).
    bool position(const std::vector<uint64_t>& copies, Vec3& out) const;
    // How many copies are within 5 m of `med`, and the furthest one's distance.
    void spread(const std::vector<uint64_t>& copies, const Vec3& med, int& close, double& furthest) const;
    // Does the live camera's view ray pass by `car`? With a TargetCar
    // camera ("Roadside" type) a false answer for a while means the copies
    // are stale (e.g. after a replay restart) and find() is needed again.
    bool in_view(const Vec3& car) const;

private:
    std::vector<uint64_t> full_scan() const;
    const LiveCamera& cam_;
};
