#include "carbox.h"
#include <algorithm>

namespace {
const double SAME = 1e-3;   // m
// Sizes a car can have (m).
const double WIDTH_MIN = 0.5, WIDTH_MAX = 1.6, TOP_MIN = 0.7, TOP_MAX = 3.5, FRONT_MIN = 1.0, FRONT_MAX = 5.0;
// Estimates from the three cars measured: rear overhang like the front's,
// and a taller car's box reaches further down (its origin is higher up).
const double REAR_EXTRA = 0.2, BOTTOM_AT_0 = 1.453, BOTTOM_PER_TOP = -1.317, BOTTOM_MIN = -1.0, BOTTOM_MAX = 0.1;

double fit_axis(double k, double lo, double hi) {
    double u = std::min(std::max(k, -1.0), 1.0);
    return lo * (1 - u) / 2 + hi * (1 + u) / 2 + (k - u);
}

// False for NaN too.
bool within(double v, double lo, double hi) { return v >= lo && v <= hi; }
}  // namespace

Vec3 fit_position(const Vec3& key, const CarBox& b) {
    return {fit_axis(key.x, -b.half_width, b.half_width), fit_axis(key.y, b.bottom, b.top),
            fit_axis(key.z, b.rear, b.front)};
}

bool box_from_opening(const Vec3& p, const Vec3& key, CarBox& box) {
    CarBox b;
    b.half_width = p.x - key.x + 1, b.top = p.y - key.y + 1, b.front = p.z - key.z + 1;
    if (!within(b.half_width, WIDTH_MIN, WIDTH_MAX) || !within(b.top, TOP_MIN, TOP_MAX) ||
        !within(b.front, FRONT_MIN, FRONT_MAX))
        return false;
    b.rear = -(b.front + REAR_EXTRA);
    b.bottom = std::min(std::max(BOTTOM_AT_0 + BOTTOM_PER_TOP * b.top, BOTTOM_MIN), BOTTOM_MAX);
    box = b;
    return true;
}

bool same_box(const CarBox& a, const CarBox& b) {
    auto eq = [](double x, double y) { return std::fabs(x - y) < SAME; };
    return eq(a.half_width, b.half_width) && eq(a.bottom, b.bottom) && eq(a.top, b.top) && eq(a.rear, b.rear) &&
           eq(a.front, b.front);
}
