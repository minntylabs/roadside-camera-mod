// Offline check that shots keep the car in view (roadview.h, shotplan.h),
// on made-up roads: view_test.exe
#include "../src/shotplan.h"
#include <cmath>
#include <cstdio>
#include <functional>

namespace {
int failed = 0;

void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

const double SPEED = 40, STEP = 2;   // m/s, m between the points
const double PI = 3.14159265358979;

// A road driven at SPEED: its curvature (1/m, + = to the right) and the
// height of the car at each distance.
RacePath road(double length, std::function<double(double)> curve, std::function<double(double)> height) {
    std::vector<Vec3> p;
    std::vector<double> t;
    double x = 0, z = 0, a = 0;
    for (double s = 0; s <= length; s += STEP) {
        p.push_back({x, height(s), z}), t.push_back(s / SPEED);
        x += std::sin(a) * STEP, z += std::cos(a) * STEP, a += curve(s) * STEP;
    }
    RacePath r;
    r.build(p, t);
    r.set_clock_offset(0);
    return r;
}
double none(double) { return 0; }
double level(double) { return 100; }

// A shot from `side` m beside the line at `spot`, `up` m above the car's line.
Shot shot_at(const RacePath& r, double spot, double side, double up, double past = 70) {
    Shot s;
    s.spot_s = spot, s.end_s = spot + past;
    s.pos = r.point(spot) + RacePath::right_of(r.direction(spot)) * side;
    s.pos.y += up;
    return s;
}

struct Seen { int shots = 0, hidden = 0, odd_length = 0, early = 0; };

// Plays the whole line; every shot must show the car all through.
Seen play(const RacePath& r, const Style& st) {
    ShotPlanner plan(r, st);
    Seen n;
    double t = 0, prog;
    Vec3 car;
    while (r.at_time(t, prog, car) && prog < r.length() - 3 * SPEED) {
        Shot s = n.shots ? plan.next(prog, SPEED, t) : plan.opening(prog, t);
        double secs = 0, at;
        while (secs < 60 && r.at_time(t + secs, at, car) && at < s.end_s) secs += 0.05;
        ++n.shots, n.hidden += !plan.in_view(s, t);
        n.odd_length += secs < 1 || secs > 25;
        n.early += s.end_s < s.spot_s;
        t += secs + 0.05;
    }
    return n;
}

CustomShot custom(CustomShot::Side side, unsigned heights) {
    CustomShot c;
    c.name = "mine", c.side = side, c.heights = heights, c.offset = 5, c.secs = 6;
    return c;
}
}  // namespace

int main() {
    const Style st;
    const RacePath flat = road(3000, none, level);
    {
        ShotPlanner p(flat, st);
        check("straight: low shot is clear", p.in_view(shot_at(flat, 500, 4, 0.1), 350 / SPEED));
        check("straight: 400 m away is clear", p.in_view(shot_at(flat, 600, 4, 1.8), 200 / SPEED));
        check("camera in the ground: not clear", !p.in_view(shot_at(flat, 500, 4, -0.5), 350 / SPEED));
    }
    {
        // Camera low down in a dip behind a 2.5 m rise, 150 m from the car.
        RacePath r = road(1500, none, [](double s) { return 100 + 2.5 * std::exp(-std::pow((s - 450) / 40, 2)); });
        ShotPlanner p(r, st);
        check("rise: low shot behind it is rejected", !p.in_view(shot_at(r, 530, 4, 0.1), 380 / SPEED));
        check("rise: from well above it is clear", p.in_view(shot_at(r, 530, 4, 8), 380 / SPEED));
        check("rise: clear once the car is over it", p.in_view(shot_at(r, 530, 4, 0.1), 455 / SPEED));
        check("rise: view lost only while driving away is rejected", !p.in_view(shot_at(r, 380, 4, 0.1, 150), 300 / SPEED));
        check("rise: ...and clear if the shot ends before it", p.in_view(shot_at(r, 380, 4, 0.1, 50), 300 / SPEED));
    }
    {
        // A right-hand quarter circle of 80 m radius from 400 m on.
        const double r0 = 80, turn_end = 400 + r0 * PI / 2;
        RacePath r = road(1500, [=](double s) { return s >= 400 && s < turn_end ? 1 / r0 : 0.0; }, level);
        ShotPlanner p(r, st);
        check("bend: across it is rejected", !p.in_view(shot_at(r, turn_end + 40, -6, 1.8), 360 / SPEED));
        check("bend: lost while driving away is rejected", !p.in_view(shot_at(r, 380, -6, 1.8, 150), 300 / SPEED));
        check("bend: ...and clear if the shot ends before it", p.in_view(shot_at(r, 340, -6, 1.8, 50), 250 / SPEED));
        check("bend: high camera over a near corner is clear", p.in_view(shot_at(r, 460, -8, 30), 400 / SPEED));
        check("bend: high camera with the car far off is rejected", !p.in_view(shot_at(r, turn_end + 60, -8, 12), 300 / SPEED));

        // The opening shot waits for the car to reach the bend, no longer.
        Shot s = p.opening(200, 200 / SPEED);
        check("opening shot before a bend: ends just before the car is lost",
              s.end_s > s.spot_s + 100 && s.end_s < turn_end && p.in_view(s, 200 / SPEED));
    }
    {
        // Nothing in the way: the same spots as with the check turned off.
        Style off = st;
        off.view_rise = -1e9, off.view_bend = 1e9;
        ShotPlanner a(flat, st), b(flat, off);
        bool same = true;
        for (double s = 100; s < 2300; s += 200) {
            Shot x = a.next(s, SPEED, s / SPEED), y = b.next(s, SPEED, s / SPEED);
            same = same && norm(x.pos - y.pos) < 1e-9 && x.end_s == y.end_s && x.type == y.type;
        }
        check("clear road: shots stay as planned", same);
    }
    // A long road with rises, dips and bends of all sizes.
    RacePath wild = road(12000, [](double s) { return 0.012 * std::sin(s / 170) * std::sin(s / 61); },
                         [](double s) { return 100 + 5 * std::sin(s / 60) + 3 * std::sin(s / 23 + 1); });
    for (const CameraType& type : builtin_types()) {
        Style s = st;
        s.mix = type.mix;
        Seen n = play(wild, s);
        std::printf("      %s: %d shots, %d hide the car, %d too short or long, %d end before the car passes\n",
                    type.name.c_str(), n.shots, n.hidden, n.odd_length, n.early);
        check("wild road: car in view in every shot", n.shots > 20 && n.hidden == 0 && n.odd_length == 0);
    }
    {
        // The player's own shot types: only ticked heights and the chosen side.
        Style s = st;
        s.mix.roadside = s.mix.low = s.mix.high = s.mix.long_lens = 0;
        s.customs = {{custom(CustomShot::Left, 1u << 1 | 1u << 4), 1}};
        ShotPlanner p(wild, s);
        bool kept = true;
        int own = 0;
        for (double t = 3; t < 270; t += 2.3) {
            double prog, end;
            Vec3 car;
            wild.at_time(t, prog, car), wild.at_time(t + 6, end, car);
            Shot x = p.next(prog, SPEED, t);
            Vec3 off = x.pos - wild.point(x.spot_s);
            double side = dot(off, RacePath::right_of(wild.direction(x.spot_s))), up = off.y + s.car_above_road;
            own += x.type == Shot::Custom;
            kept = kept && std::fabs(side - 5) < 1e-6 && ((up >= 0.5 && up <= 1) || (up >= 3 && up <= 5)) &&
                   std::fabs(x.end_s - end) < 1e-6;
        }
        check("own shot types: side, heights and time as chosen, even where none is clear", kept && own > 100);
    }
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
