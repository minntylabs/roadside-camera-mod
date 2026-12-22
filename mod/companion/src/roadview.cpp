#include "roadview.h"
#include <algorithm>
#include <cmath>

namespace {
const double LINE_STEP = 2.0;     // m between the race line points compared with the line of sight
const double TIME_STEP = 0.05;    // s between the moments checked
const double SPARE = 0.2;         // s: look at least this far past the planned end
const double LONGEST = 60.0;      // s: a car that stands still never reaches the end
const double NORMAL_SIDE = 6.0;   // m: a camera further off the line than this may see that much further off it
const double HIGH = 6.0;          // m above the road: a high camera
}  // namespace

bool RoadView::clear(Vec3 cam, double spot_s, double car_s, Vec3 car) const {
    const double ax = cam.x - car.x, az = cam.z - car.z, len2 = ax * ax + az * az;
    if (len2 < 1) return true;
    const Vec3 spot = path_.point(spot_s);
    const double side = std::hypot(cam.x - spot.x, cam.z - spot.z);
    const bool high = cam.y - (spot.y - s_.car_above_road) >= HIGH;
    const double to = std::max(car_s, spot_s);
    for (double s = std::min(car_s, spot_s) + LINE_STEP; s < to; s += LINE_STEP) {
        const Vec3 p = path_.point(s);
        const double k = std::min(std::max(((p.x - car.x) * ax + (p.z - car.z) * az) / len2, 0.0), 1.0);   // 0: car, 1: camera
        const double above = car.y + (cam.y - car.y) * k - (p.y - s_.car_above_road);
        if (above < s_.view_rise) return false;
        const double dx = p.x - car.x - ax * k, dz = p.z - car.z - az * k;
        const double limit = s_.view_bend + std::max(side - NORMAL_SIDE, 0.0) * k;
        if (dx * dx + dz * dz > limit * limit && !(high && above >= s_.view_over)) return false;
    }
    return true;
}

Watch RoadView::watch(Vec3 cam, double spot_s, double t, double end_s, double max_secs, double give_up) const {
    Watch w;
    double prog, last = -1;
    Vec3 car;
    bool seen = true;
    for (int n = 0; n * TIME_STEP < LONGEST; ++n) {
        const double u = n * TIME_STEP;
        if (!path_.at_time(t + u, prog, car)) break;
        const bool planned = prog < end_s;
        if (!planned && (u > std::max(max_secs, w.secs + SPARE) || w.lost >= 0)) break;
        if (w.pass < 0 && prog >= spot_s) w.pass = u;
        if (prog != last) seen = clear(cam, spot_s, prog, car), last = prog;
        if (!seen && w.lost < 0) w.lost = u;
        if (planned) w.secs = u + TIME_STEP, w.blocked += seen ? 0 : TIME_STEP;
        if (w.lost >= 0 && u < give_up) break;
    }
    return w;
}
