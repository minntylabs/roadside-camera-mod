#include "camwatch.h"
#include "camcheck.h"
#include "slots.h"
#include <algorithm>

namespace {
const size_t KEEP = 16;   // addresses; each costs a few reads per look
}  // namespace

bool CameraWatch::follow_trail(double now) {
    TrailEnd end = ::follow_trail(g_);
    trail_.note(now, end);
    for (uint64_t a : end.live) add(a);
    if (end.state == TrailEnd::State::Good) trail_ends_ = std::move(end.live);
    if (trail_.works()) search_.stop();
    return trail_.works();
}

bool CameraWatch::from_trail(uint64_t addr) const {
    return std::find(trail_ends_.begin(), trail_ends_.end(), addr) != trail_ends_.end();
}

void CameraWatch::update() {
    for (uint64_t a : search_.take()) add(a);
}

std::vector<uint64_t> CameraWatch::showing_others() const {
    std::vector<uint64_t> out;
    Vec3 k;
    for (uint64_t a : known_)
        if (shown_key(g_, a, k) && slot_of_opening(k) < 0 && slot_of_marker(k) < 0 && LiveCamera(g_, a).valid())
            out.push_back(a);
    return out;
}

void CameraWatch::add(uint64_t addr) {
    if (!addr || std::find(known_.begin(), known_.end(), addr) != known_.end()) return;
    known_.push_back(addr);
    if (known_.size() <= KEEP) return;
    auto gone = std::find_if(known_.begin(), known_.end(), [&](uint64_t a) { return !is_camera(g_, a); });
    if (gone != known_.end()) known_.erase(gone);
}

bool CameraWatch::knows_any() const {
    return std::any_of(known_.begin(), known_.end(), [&](uint64_t a) { return is_camera(g_, a); });
}

bool CameraWatch::look(uint64_t& addr, int& slot, uint64_t not_at) const {
    int n = 0;
    for (uint64_t a : known_) {
        if (a == not_at) continue;
        int s = slot_shown(g_, a);
        if (s >= 0 && is_camera(g_, a)) addr = a, slot = s, ++n;
    }
    return n == 1;
}
