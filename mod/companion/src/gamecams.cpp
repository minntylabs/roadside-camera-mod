#include "gamecams.h"
#include "camfile.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {
double num(const std::string& s, const char* name) { return std::atof(xml_attr(s, name).c_str()); }

// `a` turned by whole circles to be nearest to `prev`.
double unwrap(double a, double prev) { return a - 360.0 * std::round((a - prev) / 360.0); }

// Smooth curve through key k and k + 1 at `t`; the slope at each key comes
// from its neighbours (none at the ends of the movement).
double curve(const GameCam& c, size_t k, double t, double (*get)(const CamPose&)) {
    const auto& T = c.times;
    auto v = [&](size_t i) { return get(c.keys[i]); };
    auto slope = [&](size_t i) {
        size_t a = i > 0 ? i - 1 : i, b = std::min(i + 1, T.size() - 1);
        return (v(b) - v(a)) / (T[b] - T[a]);
    };
    double h = T[k + 1] - T[k], u = (t - T[k]) / h, u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * v(k) + (u3 - 2 * u2 + u) * h * slope(k) + (3 * u2 - 2 * u3) * v(k + 1) +
           (u3 - u2) * h * slope(k + 1);
}
}  // namespace

CamPose GameCam::at(double t) const {
    t += times.front();
    if (t <= times.front()) return keys.front();
    if (t >= times.back()) return keys.back();
    size_t k = size_t(std::upper_bound(times.begin(), times.end(), t) - times.begin()) - 1;
    auto c = [&](double (*get)(const CamPose&)) { return curve(*this, k, t, get); };
    CamPose p;
    p.pos = {c([](const CamPose& q) { return q.pos.x; }), c([](const CamPose& q) { return q.pos.y; }),
             c([](const CamPose& q) { return q.pos.z; })};
    p.yaw = c([](const CamPose& q) { return q.yaw; });
    p.pitch = c([](const CamPose& q) { return q.pitch; });
    p.roll = c([](const CamPose& q) { return q.roll; });
    p.fov = c([](const CamPose& q) { return q.fov; });
    return p;
}

// Each key is fitted, then the movement runs through them (assumed: the game
// does it in this order).
GameCam GameCam::fitted(const CarBox& box) const {
    GameCam c = *this;
    if (by_size)
        for (CamPose& k : c.keys) k.pos = fit_position(k.pos, box);
    c.by_size = false;
    return c;
}

std::vector<GameCam> parse_game_cams(const std::string& xml) {
    std::vector<GameCam> out;
    for (const CamElement& e : cam_elements(xml)) {
        GameCam c;
        c.slot = e.group - slot_group(0);
        if (c.slot < 0 || c.slot >= SLOT_COUNT) continue;
        std::string anim = e.text.substr(0, e.text.find("</Anim>"));   // later keys are picture effects
        c.by_size = xml_attr(anim, "PosAnimType") == "BoundingBoxSpace";
        for (size_t p = 0; (p = anim.find("<Key ", p)) != std::string::npos; ++p) {
            std::string k = anim.substr(p, anim.find('>', p) - p);
            CamPose q;
            q.pos = {num(k, "PosX"), num(k, "PosY"), num(k, "PosZ")};
            q.yaw = num(k, "Yaw"), q.pitch = num(k, "Pitch"), q.roll = num(k, "Roll"), q.fov = num(k, "FOV");
            double t = num(k, "Time");
            if (!c.keys.empty()) {
                if (t <= c.times.back()) continue;
                const CamPose& prev = c.keys.back();
                q.yaw = unwrap(q.yaw, prev.yaw), q.pitch = unwrap(q.pitch, prev.pitch);
                q.roll = unwrap(q.roll, prev.roll);
            }
            c.times.push_back(t), c.keys.push_back(q);
        }
        if (!c.keys.empty()) out.push_back(c);
    }
    return out;
}

std::vector<GameCam> load_game_cams(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return parse_game_cams(s.str());
}
