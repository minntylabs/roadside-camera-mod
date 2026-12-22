#include "camswitch.h"
#include "camlayout.h"
#include <cmath>

using namespace camlayout;

namespace {
// A key as the game stores it (degrees).
struct RawKey { float pos[3], pad, yaw, pitch, roll, pad2, fov; };

bool same(const RawKey& k, const CamPose& p) {
    auto eq = [](float a, double b) { return std::fabs(a - b) < 1e-3; };
    return eq(k.pos[0], p.pos.x) && eq(k.pos[1], p.pos.y) && eq(k.pos[2], p.pos.z) && eq(k.yaw, p.yaw) &&
           eq(k.pitch, p.pitch) && eq(k.fov, p.fov);
}
}  // namespace

void CamSwitch::forget() {
    element_.assign(cams_.size(), 0);
    for (auto& u : usable_) u.clear();
    marker_ = home_ = 0, cam_ = -1;
}

bool CamSwitch::bind() {
    forget();
    const GameProcess& g = live_.game();
    uint64_t at = live_.addr(), anim = 0;
    if (!g.get(at + CURRENT, marker_) || !g.get(at + CURRENT_ANIM, anim) || !g.get(at + CHOSEN, chosen_) ||
        !marker_ || anim != marker_ + ANIM) {
        marker_ = 0;
        return false;
    }
    uint64_t first = 0;
    RawKey shown;
    int slot = -1;
    if (g.get(marker_ + KEYS, first) && first && g.get(first, shown))
        slot = slot_of_opening({shown.pos[0], shown.pos[1], shown.pos[2]});
    const uint64_t from = marker_;
    if (slot >= 0) home_ = from, marker_ = 0;
    bool any = false;
    for (int n = -REACH; n <= REACH; ++n) {
        uint64_t e = from + int64_t(n) * ELEMENT, keys = 0;
        RawKey k;
        if (!g.get(e + KEYS, keys) || !keys || !g.get(keys, k)) continue;
        if (slot >= 0 && slot_of_marker({k.pos[0], k.pos[1], k.pos[2]}) == slot) marker_ = e;
        for (size_t c = 0; c < cams_.size(); ++c)
            if (!element_[c] && same(k, cams_[c].keys.front())) {
                element_[c] = e, any = true;
                usable_[cams_[c].slot].push_back(int(c));
                break;
            }
    }
    return any;
}

std::vector<uint64_t> CamSwitch::own_elements() const {
    std::vector<uint64_t> out;
    for (uint64_t e : {home_, marker_})
        if (e) out.push_back(e);
    return out;
}

void CamSwitch::point_at(uint64_t e) const {
    const GameProcess& g = live_.game();
    g.put(live_.addr() + CURRENT, e);
    g.put(live_.addr() + CURRENT_ANIM, e + ANIM);
}

void CamSwitch::pose(const CamPose& p) const {
    live_.set_pos(p.pos);
    live_.set_rot(p.yaw, p.pitch, p.roll);
    live_.set_fov(p.fov);
}

void CamSwitch::show(int cam, double t) {
    if (!can_show(cam)) return;
    // Read now, not only in bind(): right after a pick it may still be the old one.
    if (cam_ < 0) live_.game().get(live_.addr() + CHOSEN, chosen_);
    cam_ = cam;
    shown_ = cams_[cam].fitted(box_);
    point_at(element_[cam]);
    pose(shown_.at(t));
}

void CamSwitch::move(double t) const {
    if (cam_ >= 0 && shown_.moves()) pose(shown_.at(t));
}

void CamSwitch::show_marker() {
    uint64_t e = 0;
    if (!marker_ || (cam_ < 0 && live_.game().get(live_.addr() + CURRENT, e) && e == marker_)) return;
    cam_ = -1;
    point_at(marker_);
    live_.set_rot(0, 0, 0);   // else the last camera's angle is added to the aim
}

// The marker with a position near the car: the game was still placing its
// opening camera when we switched away from it.
bool CamSwitch::at_opening(const Vec3& p) const {
    uint64_t e = 0;
    return home_ && is_near_car(p) && live_.game().get(live_.addr() + CURRENT, e) && (e == home_ || e == marker_);
}

bool CamSwitch::on_opening() const {
    uint64_t e = 0;
    return home_ && live_.game().get(live_.addr() + CURRENT, e) && e == home_;
}

bool CamSwitch::still_showing() const {
    uint64_t e = 0;
    int32_t chosen = 0;
    return cam_ >= 0 && live_.game().get(live_.addr() + CURRENT, e) && e == element_[cam_] &&
           live_.game().get(live_.addr() + CHOSEN, chosen) && chosen == chosen_;
}
