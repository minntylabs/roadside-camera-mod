// The live replay camera: position (3 doubles) that the game reads every
// frame while a WorldSpace file camera shows, plus FOV and rotation
// (f32 radians) in the object pointed to by the qword at live - 0x18.
// See README "livepos" for how these were found.
#pragma once
#include "memscan.h"

class LiveCamera {
public:
    explicit LiveCamera(const GameProcess& g, uint64_t addr = 0) : g_(g), addr_(addr) {}
    // Finds the live position of the showing camera whose file key is
    // `marker`, read-only: of all copies of it, the one with the live
    // camera's layout around it (FOV object pointer at -0x18, view matrix
    // at +0x168 placed at the marker). Works paused. False if not exactly
    // one copy matches.
    bool find(const Vec3& marker);
    // Use the live camera at `addr` (camwatch.h finds it).
    void attach(uint64_t addr) { addr_ = addr; }
    // Does `a` look like the live camera, standing at `marker`?
    bool is_live_layout(uint64_t a, const Vec3& marker) const;
    // Older write test (each copy lifted briefly; keep the one whose change
    // spreads to the others). Writes into ~140 game objects: test use only.
    bool find_by_spread(const Vec3& marker);
    // Camera position and unit forward (aim) from the view matrix (f32 4x4,
    // row-vector form) at `live` + 0x168. False if it is not a valid view.
    bool view_of(uint64_t live, Vec3& pos, Vec3& fwd) const;
    bool view(Vec3& pos, Vec3& fwd) const { return view_of(addr_, pos, fwd); }
    uint64_t addr() const { return addr_; }
    const GameProcess& game() const { return g_; }
    // Still a camera (FOV object reachable)? False e.g. after the game exits.
    bool valid() const { return addr_ && fov_addr() != 0; }
    bool pos(Vec3& out) const { return g_.get(addr_, out); }
    bool set_pos(const Vec3& p) const { return g_.put(addr_, p); }
    bool set_fov(double deg) const;
    // Cameras the game aims at the car: added to the aim.
    bool set_rot(double yaw_deg, double pitch_deg, double roll_deg = 0) const;

private:
    uint64_t fov_addr() const { return fov_addr_of(addr_); }
    uint64_t fov_addr_of(uint64_t live) const;
    int spread(uint64_t a, const std::vector<uint64_t>& copies, double y) const;
    const GameProcess& g_;
    uint64_t addr_;
};
