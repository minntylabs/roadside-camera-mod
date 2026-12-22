#include "carfind.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
const double MAX_RANGE = 6000.0;    // m along the ray
const double PERP_BASE = 4.0;       // m off the ray allowed near the camera...
const double PERP_SLOPE = 0.012;    // ...plus this much per metre of range
const double MIN_SPEED = 3.0;       // m/s average to count as moving

bool on_ray(double x, double y, double z, const Vec3& c, const Vec3& f) {
    double dx = x - c.x, dy = y - c.y, dz = z - c.z;
    double a = dx * f.x + dy * f.y + dz * f.z;
    if (!(a > 2.0 && a < MAX_RANGE)) return false;
    double lim = PERP_BASE + PERP_SLOPE * a;
    double perp2 = dx * dx + dy * dy + dz * dz - a * a;
    return perp2 < lim * lim;
}

double dist(const Vec3& a, const Vec3& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                     (a.z - b.z) * (a.z - b.z));
}
}  // namespace

std::vector<uint64_t> CarFinder::full_scan() const {
    std::vector<uint64_t> hits;
    for_each_chunk(cam_.game(), [&](uint64_t a, const double* v, size_t n) {
        Vec3 c, f;
        if (!cam_.view(c, f)) return true;           // ray as of this chunk's read
        for (size_t i = 0; i + 2 < n; ++i)
            if (on_ray(v[i], v[i + 1], v[i + 2], c, f)) hits.push_back(a + i * 8);
        return true;
    });
    std::sort(hits.begin(), hits.end());
    hits.erase(std::unique(hits.begin(), hits.end()), hits.end());
    return hits;
}

std::vector<uint64_t> CarFinder::find(double secs) {
    std::map<uint64_t, Vec3> last;
    std::map<uint64_t, double> moved;
    bool first = true;
    for (uint64_t a : full_scan()) last[a] = {}, moved[a] = 0.0;
    DWORD t0 = GetTickCount();
    while ((GetTickCount() - t0) < secs * 1000 && !last.empty()) {
        Vec3 c, f;
        if (cam_.view(c, f)) {
            for (auto it = last.begin(); it != last.end();) {
                Vec3 v;
                bool ok = cam_.game().get(it->first, v) && std::isfinite(v.x) &&
                          std::isfinite(v.y) && std::isfinite(v.z) && on_ray(v.x, v.y, v.z, c, f);
                if (!ok) { it = last.erase(it); continue; }
                if (!first) moved[it->first] += dist(v, it->second);
                it->second = v;
                ++it;
            }
            first = false;
        }
        Sleep(300);
    }
    double took = (GetTickCount() - t0) / 1000.0;
    std::vector<uint64_t> out;
    for (auto& kv : last)
        if (moved[kv.first] >= MIN_SPEED * took * 0.8) out.push_back(kv.first);
    return out;
}

bool CarFinder::in_view(const Vec3& car) const {
    Vec3 c, f;
    return cam_.view(c, f) && on_ray(car.x, car.y, car.z, c, f);
}

bool CarFinder::position(const std::vector<uint64_t>& copies, Vec3& out) const {
    std::vector<double> xs, ys, zs;
    for (uint64_t a : copies) {
        Vec3 v;
        if (cam_.game().get(a, v)) xs.push_back(v.x), ys.push_back(v.y), zs.push_back(v.z);
    }
    if (xs.empty()) return false;
    auto med = [](std::vector<double>& v) {
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        return v[v.size() / 2];
    };
    out = {med(xs), med(ys), med(zs)};
    return true;
}

void CarFinder::spread(const std::vector<uint64_t>& copies, const Vec3& med, int& close, double& furthest) const {
    close = 0, furthest = 0;
    for (uint64_t a : copies) {
        Vec3 v;
        if (!cam_.game().get(a, v)) continue;
        double d = dist(v, med);
        if (d < 5.0) ++close;
        furthest = std::max(furthest, d);
    }
}
