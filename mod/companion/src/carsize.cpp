#include "carsize.h"

namespace {
const double STEADY_SECS = 0.035;   // the position must hold this long: two game frames, one at 30 fps
const double WAIT_SECS = 0.12;      // hold up the first shot no longer than this
const double OTHER_SECS = 0.3;      // another camera on screen this long was a real choice
}  // namespace

void CarSize::set_line(const std::string& name, int car) {
    const bool same_car = car > 0 ? car == car_ : car_ == 0 && name == line_;
    line_ = name, car_ = car;
    if (!same_car) known_ = looking_ = done_ = false;   // an opening camera on screen is judged again
}

void CarSize::new_camera() {
    known_ = false;
    left_opening();
}

bool CarSize::on_opening(uint64_t cam, double now, const Vec3& p, const Vec3& key) {
    if (done_) return false;
    if (!looking_) looking_ = true, since_ = now, at_since_ = -1;
    CarBox b;
    if (!box_from_opening(p, key, b)) at_since_ = -1;
    else if (at_since_ < 0 || norm(p - at_) > 1e-6) at_ = p, at_since_ = now;
    else if (now - at_since_ >= STEADY_SECS) {
        auto other = others_.find(cam);
        take(b, other != others_.end() && other->second.last - other->second.first >= OTHER_SECS);
        if (other != others_.end()) others_.erase(other);
        done_ = true;
        return false;
    }
    return now - since_ < WAIT_SECS;
}

void CarSize::take(const CarBox& b, bool picked) {
    const bool same_size = have_last_ && same_box(b, last_), other_car = car_ > 0 && last_car_ != car_;
    if (same_size && other_car && !picked) {   // left over from the last replay
        known_ = false;
        return;
    }
    box_ = last_ = b;
    known_ = have_last_ = true;
    if (!same_size || other_car) last_car_ = 0;   // until following(): it may be the replay of another race
}
