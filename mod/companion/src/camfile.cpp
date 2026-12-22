#include "camfile.h"
#include "shake.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

std::string xml_attr(const std::string& s, const char* name) {
    std::string key = std::string(" ") + name + "=\"";
    size_t p = s.find(key);
    if (p == std::string::npos) return {};
    p += key.size();
    return s.substr(p, s.find('"', p) - p);
}

namespace {
struct Cam { size_t start, end; int group; };

// <Cam> elements (with their leading indent and trailing newline).
std::vector<Cam> cams_of(const std::string& x) {
    std::vector<Cam> out;
    size_t p = 0;
    while ((p = x.find("<Cam ", p)) != std::string::npos) {
        size_t e = x.find("</Cam>", p);
        if (e == std::string::npos) break;
        size_t start = p;
        while (start > 0 && (x[start - 1] == ' ' || x[start - 1] == '\t')) --start;
        e += 6;
        while (e < x.size() && (x[e] == ' ' || x[e] == '\t')) ++e;
        if (e < x.size() && x[e] == '\r') ++e;
        if (e < x.size() && x[e] == '\n') ++e;
        std::string head = x.substr(p, x.find('>', p) - p);
        out.push_back({start, e, std::atoi(xml_attr(head, "Group").c_str())});
        p = e;
    }
    return out;
}

// First key position of a camera element, or false if it has none.
bool key_pos(const std::string& cam, Vec3& p) {
    std::string x = xml_attr(cam, "PosX"), y = xml_attr(cam, "PosY"), z = xml_attr(cam, "PosZ");
    if (x.empty() || y.empty() || z.empty()) return false;
    p = {std::atof(x.c_str()), std::atof(y.c_str()), std::atof(z.c_str())};
    return true;
}

// Marker of older versions' "Roadside Smooth" (slot 9, "Rear Facing").
const Vec3 OLD_SMOOTH{-2123.8203125, 148.7109375, -2953.1171875};
}  // namespace

std::vector<CamElement> cam_elements(const std::string& xml) {
    std::vector<CamElement> out;
    for (const Cam& c : cams_of(xml)) out.push_back({c.group, xml.substr(c.start, c.end - c.start)});
    return out;
}

int count_cams(const std::string& xml) {
    if (xml.find("<Cams") == std::string::npos) return -1;
    return int(cams_of(xml).size());
}

bool has_roadside_cams(const std::string& xml) {
    for (const Cam& c : cams_of(xml)) {
        Vec3 p;
        if (!key_pos(xml.substr(c.start, c.end - c.start), p)) continue;
        if (slot_of_marker(p) >= 0 || norm(p - OLD_SMOOTH) < 1e-3) return true;
    }
    return false;
}

namespace {
// One still camera of the mod, aimed at the car by the game.
std::string still_cam(int slot, int group, const char* pos_type, const Vec3& m, double fov) {
    char key[200];
    std::snprintf(key, sizeof key,
                  "<Key Time=\"0.000000\" PosX=\"%f\" PosY=\"%f\" PosZ=\"%f\" Yaw=\"0.000000\" "
                  "Pitch=\"0.000000\" Roll=\"0.000000\" FOV=\"%f\" TimeC0=\"0\"/>",
                  m.x, m.y, m.z, fov);
    const char* NL = "\r\n";
    std::string s;
    s += "  <Cam Version=\"3\" Group=\"" + std::to_string(group) +
         "\" Type=\"Animateable\" CameraManShakeOn=\"0\" CameraManShakeAngVelModOn=\"0\" AutoZoomOn=\"0\" "
         "TargetSmoothingOn=\"0\" OverrideShakyCamParams=\"1\" OverrideTargetSmoothingParams=\"0\" "
         "AutoZoomScale=\"1.000000\" AllowSeemlessTransition=\"0\">" + NL;
    // Handheld shots (shake.h; in both cameras, as the game may keep the
    // numbers of the one it opened with): shake off here, switched on live; Scale1 /
    // Scale2 are overwritten live too; AngVelModAngVel0 tags the slot.
    char shaky[400];
    std::snprintf(shaky, sizeof shaky,
                  "    <ShakyCamParams Freq1=\"%f\" Scale1=\"0.500000\" Freq2=\"%f\" Scale2=\"0.180000\" "
                  "PitchScale=\"%f\" FOVCompensate=\"0.970000\" AngVelModAngVel0=\"%f\" "
                  "AngVelModAngVel1=\"1.500000\" AngVelModScale0=\"0.000000\" AngVelModScale1=\"3.000000\" "
                  "AngVelModIncSpeed=\"7.000000\" AngVelModDecSpeed=\"1.300000\" AngVelModOffAxisScale=\"0.100000\"/>",
                  SHAKE_FREQ1, SHAKE_FREQ2, SHAKE_PITCH, shake_tag(slot));
    s += shaky + std::string(NL);
    s += std::string("    <Anim PosAnimType=\"") + pos_type + "\" RotAnimType=\"TargetCar\" TimeAnimType=\"PathIndependent\" "
         "IsInCockpit=\"0\" ConstVelCamSpeed=\"0.000000\" EaseIn=\"0.000000\" EaseOut=\"0.000000\" "
         "NumKeys=\"1\">" + NL;
    s += std::string("      ") + key + NL;
    s += std::string("    </Anim>") + NL;
    s += std::string("    <PostEffectsAnim DOFMode=\"Off\" MotionBlurAmount=\"0.150000\" NumKeys=\"0\"/>") + NL;
    s += std::string("    <FadeInOptions Duration=\"0.000000\"/>") + NL;
    s += std::string("    <FadeOutOptions Duration=\"0.000000\"/>") + NL;
    s += std::string("    <CameraPhysics NumLayers=\"0\"/>") + NL;
    s += std::string("    <DynamicLimiting JumpPredictionTime=\"0.000000\" DynamicLimitCurrentZoneForward=\"0.000000\" "
                     "DynamicLimitNextZoneForward=\"0.000000\"/>") + NL;
    s += std::string("  </Cam>") + NL;
    return s;
}
}  // namespace

std::string opening_cam(int slot) {
    return still_cam(slot, slot_group(slot), "BoundingBoxSpace", slot_opening(slot), 45);
}

std::string marker_cam(int slot) { return still_cam(slot, SPARE_GROUP, "WorldSpace", slot_marker(slot), 40); }

std::string build_cams(const std::string& game, const SlotFlags& ours, std::string& err) {
    auto gc = cams_of(game);
    if (gc.empty()) { err = "the game's camera file has no cameras"; return {}; }
    SlotFlags done{};
    std::string body, spare;
    for (const Cam& c : gc) {
        int slot = c.group - slot_group(0);
        if (slot >= 0 && slot < SLOT_COUNT && ours[slot]) {
            if (!done[slot]) body += opening_cam(slot), done[slot] = true;   // where the first one was
            std::string cam = game.substr(c.start, c.end - c.start), from = " Group=\"" + std::to_string(c.group) + "\"";
            cam.replace(cam.find(from), from.size(), " Group=\"" + std::to_string(SPARE_GROUP) + "\"");
            spare += cam;
            continue;
        }
        body += game.substr(c.start, c.end - c.start);
    }
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (ours[s] && !done[s]) body += opening_cam(s);
    for (int s = 0; s < SLOT_COUNT; ++s)
        if (ours[s]) spare += marker_cam(s);
    if (ours == SlotFlags{}) spare += marker_cam(0);   // so that the file is known as ours
    std::string head = game.substr(0, gc.front().start), tail = game.substr(gc.back().end);
    std::string out = head + body + spare + tail;
    size_t p = out.find(" NumCams=\"");
    if (p == std::string::npos || p > head.size()) { err = "no NumCams in the game's file"; return {}; }
    p += 10;
    out.replace(p, out.find('"', p) - p, std::to_string(cams_of(out).size()));
    return out;
}
