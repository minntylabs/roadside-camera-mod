#include "livecam.h"
#include "vec.h"
#include <algorithm>
#include <cmath>

static const double DEG = 3.14159265358979323846 / 180.0;

uint64_t LiveCamera::fov_addr_of(uint64_t live) const {
    uint64_t obj = 0;
    if (!g_.get(live - 0x18, obj)) return 0;
    float fov = 0;
    if (!g_.get(obj + 0x30, fov) || !(fov > 0.01f && fov < 3.0f)) return 0;
    return obj + 0x30;
}

bool LiveCamera::set_fov(double deg) const {
    uint64_t a = fov_addr();
    return a && g_.put(a, float(deg * DEG));
}

bool LiveCamera::set_rot(double yaw_deg, double pitch_deg, double roll_deg) const {
    uint64_t a = fov_addr();
    float r[3] = {float(yaw_deg * DEG), float(pitch_deg * DEG), float(roll_deg * DEG)};
    return a && g_.write(a - 0x10, r, sizeof r);
}

int LiveCamera::spread(uint64_t a, const std::vector<uint64_t>& copies, double y) const {
    const double lift = 40.0;
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 60) {
        g_.put(a + 8, y + lift);
        Sleep(5);
    }
    int moved = 0;
    for (uint64_t c : copies) {
        double v;
        if (c != a && g_.get(c + 8, v) && std::fabs(v - (y + lift)) < 0.5) ++moved;
    }
    g_.put(a + 8, y);
    Sleep(20);
    return moved;
}

bool LiveCamera::view_of(uint64_t live, Vec3& out, Vec3& fwd) const {
    float m[16];
    if (!g_.read(live + 0x168, m, sizeof m)) return false;
    for (float v : m)
        if (!std::isfinite(v)) return false;
    // Rotation rows must be orthonormal.
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            double d = 0;
            for (int k = 0; k < 3; ++k) d += double(m[i * 4 + k]) * m[j * 4 + k];
            if (std::fabs(d - (i == j ? 1.0 : 0.0)) > 1e-3) return false;
        }
    // Row 3 = -pos . R, so pos = -(row 3) . R^T.
    double p[3];
    for (int i = 0; i < 3; ++i) {
        double d = 0;
        for (int k = 0; k < 3; ++k) d += double(m[12 + k]) * m[i * 4 + k];
        p[i] = -d;
    }
    out = {p[0], p[1], p[2]};
    // Forward = column 2 of the rotation.
    double f[3] = {m[2], m[6], m[10]};
    double len = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    fwd = {f[0] / len, f[1] / len, f[2] / len};
    return true;
}

bool LiveCamera::is_live_layout(uint64_t a, const Vec3& marker) const {
    Vec3 v, f;
    if (!fov_addr_of(a) || !view_of(a, v, f)) return false;
    const double tol = 0.05;
    return std::fabs(v.x - marker.x) < tol && std::fabs(v.y - marker.y) < tol &&
           std::fabs(v.z - marker.z) < tol;
}

bool LiveCamera::find(const Vec3& marker) {
    uint64_t hit = 0;
    int n = 0;
    for (uint64_t a : scan_f64(g_, marker, 1e-3))
        if (is_live_layout(a, marker)) { hit = a; ++n; }
    if (n != 1) return false;
    addr_ = hit;
    return true;
}

bool LiveCamera::find_by_spread(const Vec3& marker) {
    const double r = 1e-3;
    std::vector<uint64_t> copies = scan_f64(g_, marker, r);
    uint64_t best = 0;
    int best_n = 0;
    for (uint64_t a : copies) {
        int n = spread(a, copies, marker.y);
        if (n > best_n) { best = a; best_n = n; }
    }
    // The root's change reaches most copies; a downstream copy reaches few.
    if (!best || best_n < int(copies.size()) / 2) return false;
    addr_ = best;
    return true;
}
