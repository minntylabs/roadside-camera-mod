// Offline check of the car's size: how cameras are fitted to it, and when a
// measured size is believed. The numbers were measured in the game.
#include "../src/carsize.h"
#include "../src/gamecams.h"
#include <cstdio>

namespace {
int failed = 0;
void check(const std::string& what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failed;
}

// One view of a car: file position, and where the game put the camera.
struct View { Vec3 key, live; };
struct Car { const char* name; CarBox box; double worst; std::vector<View> views; };

const std::vector<Car> CARS = {
    {"BMW Isetta", {0.802, -0.225, 1.196, -1.317, 1.418}, 0.32, {
        {{1.6215, 1.2552, -1.8304}, {1.4236, 1.4511, -2.1471}},
        {{-5.2977, 0.6688, 0.1510}, {-5.0998, 0.9606, 0.2574}},
        {{-0.2578, 1.0545, 2.5673}, {-0.2068, 1.2505, 2.9858}},
        {{-1.4415, 1.4377, -1.6666}, {-1.2437, 1.6336, -1.9833}},
        {{1.4725, 0.9711, -1.5615}, {1.2747, 1.1754, -1.8781}},
        {{1.2272, 0.0305, 1.5431}, {1.0293, 0.5071, 1.9616}},
        {{-1.2532, 0.0242, 1.5953}, {-1.0554, 0.5026, 2.0138}},
        {{-0.0602, 1.3656, -2.4594}, {-0.0483, 1.5615, -2.7761}},
        {{-0.2989, 1.6898, 2.1179}, {-0.2398, 1.8857, 2.5364}},
        {{2.4555, 0.8210, 1.1828}, {2.2577, 1.0688, 1.6013}},
        {{3.9934, 0.9724, 0.2687}, {3.7955, 1.1764, 0.4183}},
        {{0.0839, 1.4618, 6.6669}, {0.0673, 1.6577, 7.0853}},
        {{1.4400, 2.6878, -3.5721}, {1.2422, 2.8838, -3.8888}},
        {{1.5981, 0.1704, -3.8436}, {1.4003, 0.6064, -4.1603}},
        {{-4.8207, 6.9953, -2.3215}, {-4.6229, 7.1913, -2.6381}},
        {{-5.5650, -0.0148, -0.1742}, {-5.3672, 0.4749, -0.1873}},
        {{-1.3717, 0.4124, 1.7661}, {-1.1739, 0.7784, 2.1845}},
        {{-0.0151, 1.3415, -0.3463}, {-0.0121, 1.5374, -0.4226}},
        {{0.0021, 1.6673, -0.3875}, {0.0017, 1.8632, -0.4790}},
        {{-0.0039, 1.5628, -0.0161}, {-0.0031, 1.7588, 0.0289}},
        {{0.0015, 1.6318, -0.0586}, {0.0012, 1.8278, -0.0293}},
        {{-0.0101, 0.1044, -0.8839}, {-0.0081, 0.5596, -1.1580}},
        {{-1.3278, 0.1535, -0.8886}, {-1.1300, 0.5945, -1.1643}},
        {{-1.0507, -0.0845, 0.0123}, {-0.8528, 0.4253, 0.0678}},
        {{-0.8478, -0.1279, 0.8910}, {-0.6801, 0.3945, 1.2694}},
        {{0.0489, 0.1979, 0.6459}, {0.0392, 0.6260, 0.9343}},
        {{1.0829, 0.0350, 0.6508}, {0.8851, 0.5102, 0.9409}},
        {{0.0187, 0.6597, -1.0234}, {0.0150, 0.9541, -1.3401}},
        {{0.0221, 6.7528, -0.3193}, {0.0177, 6.9487, -0.3858}},
        {{0.2158, 0.8051, -0.6689}, {0.1731, 1.0574, -0.8638}},
    }},
    {"GMC K5 Jimmy", {1.16, -0.714, 1.641, -2.774, 2.514}, 0.07, {
        {{-0.2578, 1.0545, 2.5673}, {-0.2989, 1.6959, 4.0817}},
        {{-5.2977, 0.6688, 0.1510}, {-5.4572, 1.2514, 0.2697}},
        {{-0.2989, 1.6898, 2.1179}, {-0.3466, 2.3312, 3.6323}},
        {{-5.5650, -0.0148, -0.1742}, {-5.7245, 0.4465, -0.5901}},
        {{-1.3717, 0.4124, 1.7661}, {-1.5312, 0.9494, 3.2804}},
        {{-0.0151, 1.3415, -0.3463}, {-0.0175, 1.9828, -1.0451}},
        {{0.0187, 0.6597, -1.0234}, {0.0216, 1.2407, -2.7969}},
        {{0.0221, 6.7528, -0.3193}, {0.0256, 7.3942, -0.9738}},
        {{0.2158, 0.8051, -0.6689}, {0.2502, 1.4119, -1.8980}},
        {{2.2000, 1.3000, -3.5000}, {2.3595, 1.9414, -5.2735}},
        {{-1.4415, 1.4377, -1.6666}, {-1.6010, 2.0790, -3.4401}},
        {{1.4725, 0.9711, -1.5615}, {1.6320, 1.6073, -3.3350}},
        {{1.2272, 0.0305, 1.5431}, {1.3867, 0.4998, 3.0575}},
        {{-1.2532, 0.0242, 1.5953}, {-1.4127, 0.4924, 3.1096}},
        {{-0.0602, 1.3656, -2.4594}, {-0.0698, 2.0070, -4.2330}},
        {{2.4555, 0.8210, 1.1828}, {2.6150, 1.4306, 2.6971}},
        {{1.6215, 1.2552, -1.8304}, {1.7810, 1.8966, -3.6039}},
    }},
    {"AM Vulcan", {1.201, -0.041, 1.217, -2.797, 2.766}, 0.19, {
        {{-0.2578, 1.0545, 2.5673}, {-0.3096, 1.2718, 4.3336}},
        {{-1.4415, 1.4377, -1.6666}, {-1.6425, 1.6550, -3.4640}},
        {{1.4725, 0.9711, -1.5615}, {1.6735, 1.1991, -3.3588}},
        {{1.2272, 0.0305, 1.5431}, {1.4282, 0.6072, 3.3093}},
        {{-1.2532, 0.0242, 1.5953}, {-1.4542, 0.6033, 3.3615}},
        {{-0.0602, 1.3656, -2.4594}, {-0.0723, 1.5829, -4.2568}},
        {{-5.2977, 0.6688, 0.1510}, {-5.4987, 1.0089, 0.4045}},
        {{-0.2989, 1.6898, 2.1179}, {-0.3590, 1.9071, 3.8841}},
        {{2.4555, 0.8210, 1.1828}, {2.6565, 1.1047, 2.9490}},
        {{1.6215, 1.2552, -1.8304}, {1.8225, 1.4725, -3.6278}},
        {{-5.5650, -0.0148, -0.1742}, {-5.7660, 0.5787, -0.5001}},
        {{-1.3717, 0.4124, 1.7661}, {-1.5727, 0.8475, 3.5323}},
        {{-0.0151, 1.3415, -0.3463}, {-0.0181, 1.5588, -0.9788}},
        {{0.0187, 0.6597, -1.0234}, {0.0224, 1.0032, -2.8208}},
        {{0.0221, 6.7528, -0.3193}, {0.0265, 6.9701, -0.9038}},
        {{0.2158, 0.8051, -0.6689}, {0.2591, 1.0947, -1.8762}},
    }},
};

void check_fit() {
    for (const Car& c : CARS) {
        double worst = 0, estimated = 0;
        for (const View& v : c.views) worst = std::max(worst, norm(fit_position(v.key, c.box) - v.live));
        check(std::string(c.name) + ": cameras fitted within 1 mm", worst < 1e-3 * 1.8);   // 1 mm per axis
        const Vec3 key = slot_opening(4);
        CarBox b;
        const bool ok = box_from_opening(fit_position(key, c.box), key, b);
        check(std::string(c.name) + ": width, top and front read from the opening camera",
              ok && std::fabs(b.half_width - c.box.half_width) < 1e-6 && std::fabs(b.top - c.box.top) < 1e-6 &&
                  std::fabs(b.front - c.box.front) < 1e-6 && b.bottom < b.top);
        for (const View& v : c.views) estimated = std::max(estimated, norm(fit_position(v.key, b) - v.live));
        std::printf("      with rear and bottom estimated: worst %.0f cm\n", estimated * 100);
        check(std::string(c.name) + ": ...and the estimate is as good as planned", estimated < c.worst);
    }
    CarBox b;
    const Vec3 key = slot_opening(0);
    check("not an opening camera's position: no size",
          !box_from_opening({0, 100, 1200}, key, b) && !box_from_opening({-1.2, 1.1, 3}, key, b) &&
              !box_from_opening({std::nan(""), 2, 7}, key, b));
}

void check_cams() {
    auto cam = [](const char* type) {
        return std::string("<Cam Group=\"5\"><Anim PosAnimType=\"") + type +
               "\"><Key Time=\"0\" PosX=\"0\" PosY=\"0\" PosZ=\"0\" FOV=\"45\"/>"
               "<Key Time=\"2\" PosX=\"0\" PosY=\"0\" PosZ=\"3\" FOV=\"45\"/></Anim></Cam>\n";
    };
    auto cams = parse_game_cams("<Cams>\n" + cam("BoundingBoxSpace") + cam("CarSpace") + "</Cams>");
    check("camera file: which cameras go by the car's size", cams.size() == 2 && cams[0].by_size && !cams[1].by_size);
    if (cams.size() != 2) return;
    const CarBox& box = CARS[0].box;
    const Vec3 a = fit_position({0, 0, 0}, box), b = fit_position({0, 0, 3}, box);
    const GameCam fitted = cams[0].fitted(box);
    check("moving camera: each key fitted, the movement in between",
          norm(fitted.at(0).pos - a) < 1e-9 && norm(fitted.at(2).pos - b) < 1e-9 && norm(fitted.at(1).pos - (a + b) * 0.5) < 1e-9);
    check("other cameras stay as in the file", norm(cams[1].fitted(box).at(2).pos - Vec3{0, 0, 3}) < 1e-9);
}

// Shows the opening camera at `p` for up to a second; how long it was held.
double open(CarSize& s, double& now, const Vec3& p) {
    const double from = now;
    double held = 0;
    for (; now < from + 1; now += 0.01)
        if (s.on_opening(1, now, p, slot_opening(0))) held = now - from + 0.01;
    s.left_opening();
    return held;
}

void check_trust() {
    const Vec3 a = fit_position(slot_opening(0), CARS[1].box), b = fit_position(slot_opening(0), CARS[2].box);
    auto front = [](const CarSize& s) { return s.box() ? s.box()->front : 0.0; };
    double now = 100;
    CarSize s;
    s.new_camera(), s.set_line("a", 1);
    const double held = open(s, now, a);
    check("first replay: size read within a few frames", s.box() && held > 0.02 && held < 0.06);
    s.following();
    s.new_camera(), s.set_line("a2", 1), open(s, now, a);
    check("the same car in another race: believed", s.box());
    s.following();
    s.new_camera(), s.set_line("b", 2);
    check("another car: size not known until read", !s.box());
    open(s, now, a);
    check("same size on another car: left over, not believed", !s.box());
    s.new_camera(), open(s, now, a);
    check("...nor when the replay is opened again", !s.box());
    s.new_camera(), open(s, now, b);
    check("another size: believed", std::fabs(front(s) - CARS[2].box.front) < 1e-6);
    s.following();

    s.new_camera(), s.set_line("c", 3);
    s.saw_other(1, now), s.saw_other(1, now + 0.5), now += 0.6, open(s, now, b);
    check("same size on another car, picked after another camera: believed", s.box());
    s.following(), s.new_camera(), s.set_line("d", 4);
    s.saw_other(1, now), s.saw_other(1, now + 0.5), s.driving(), now += 0.6, open(s, now, b);
    check("...but not if that camera was on screen before the race", !s.box());

    s.new_camera(), s.set_line("old", 0), open(s, now, b);
    check("race line without a car number: believed", s.box());

    s.set_line("d", 4), s.new_camera(), open(s, now, b);   // not known: d's car against no car
    s.new_camera(), open(s, now, a);                       // a saved replay of another car: never followed
    s.new_camera(), open(s, now, a);                       // back to the latest race
    check("size left over from a replay of another race: not believed", !s.box());

    s.new_camera();
    const double late = open(s, now, {0, 100, 1200});
    check("no position that fits a car: the shot waits no longer than 0.13 s", !s.box() && late > 0.1 && late <= 0.13);
}
}  // namespace

int main() {
    check_fit();
    check_cams();
    check_trust();
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
