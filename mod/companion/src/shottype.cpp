#include "shottype.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

const HeightRange HEIGHTS[HEIGHT_RANGES] = {
    {0, 0.5, "0-0.5 m"}, {0.5, 1, "0.5-1 m"}, {1, 2, "1-2 m"},     {2, 3, "2-3 m"},     {3, 5, "3-5 m"},
    {5, 10, "5-10 m"},   {10, 20, "10-20 m"}, {20, 30, "20-30 m"}, {30, 50, "30-50 m"}, {50, 100, "50-100 m"},
};

double pass_fraction(CustomShot::Pass p) {
    switch (p) {
    case CustomShot::Early: return 0.25;
    case CustomShot::Middle: return 0.5;
    case CustomShot::Late: return 0.75;
    case CustomShot::Never: return 1.0;
    }
    return 0.5;
}

bool is_builtin_shot_name(const std::string& name) {
    for (const char* b : {"Roadside", "Low", "High", "Long lens", "Handheld"})
        if (name == b) return true;
    return false;
}

std::string name_problem(const std::string& name, const char* what) {
    if (name.empty() || name.find_first_not_of(' ') == std::string::npos) return std::string("Give the ") + what + " a name.";
    if (name.size() > MAX_NAME) return "Names can be at most " + std::to_string(MAX_NAME) + " characters long.";
    if (name.front() == ' ' || name.back() == ' ') return "Names can't start or end with a space.";
    for (unsigned char c : name)
        if (c < 32 || c == '=' || c == '[' || c == ']' || c == '#') return "Names can't contain = [ ] or #.";
    return {};
}

namespace {
const char* SIDES[] = {"left", "right", "random"};
const char* PASSES[] = {"early", "middle", "late", "never"};
const char* WHERES[] = {"anywhere", "straights", "bends"};

template <size_t N> int word_index(const char* (&words)[N], const std::string& v) {
    for (size_t i = 0; i < N; ++i)
        if (v == words[i]) return int(i);
    return -1;
}

bool number(const std::string& v, double& d) {
    char* end = nullptr;
    d = std::strtod(v.c_str(), &end);
    return !v.empty() && !*end;
}

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}
}  // namespace

const char* SHOT_KEYS_HELP =
    "# side: left / right / random, seen from the camera looking back at the\r\n"
    "# approaching car. offset: metres from the racing line, at least 1.\r\n"
    "# heights: metre ranges above the road, each shot picks one at random:\r\n"
    "# 0-0.5, 0.5-1, 1-2, 2-3, 3-5, 5-10, 10-20, 20-30, 30-50, 50-100.\r\n"
    "# zoom: as the camera types' zoom (0, 6, 9 or 14). time: shot time (s).\r\n"
    "# passes: when the car passes the camera: early / middle / late / never.\r\n"
    "# used_on: anywhere / straights / bends. shake: handheld shake strength\r\n"
    "# (0 = off, 1 = normal; roadside.ini sets what normal is).\r\n";

bool read_shot_key(CustomShot& s, const std::string& k, const std::string& v) {
    double d = 0;
    int w = -1;
    if (k == "name") s.name = v;
    else if (k == "side" && (w = word_index(SIDES, v)) >= 0) s.side = CustomShot::Side(w);
    else if (k == "passes" && (w = word_index(PASSES, v)) >= 0) s.pass = CustomShot::Pass(w);
    else if (k == "used_on" && (w = word_index(WHERES, v)) >= 0) s.where = CustomShot::Where(w);
    else if (k == "offset" && number(v, d) && d >= 0) s.offset = std::max(d, MIN_OFFSET);   // older files: 0 = on the line
    else if (k == "zoom" && number(v, d) && d >= 0) s.zoom = d;
    else if (k == "time" && number(v, d) && d > 0) s.secs = d;
    else if (k == "shake" && number(v, d) && d >= 0) s.shake = d;
    else if (k == "heights") {
        unsigned bits = 0;
        for (size_t a = 0; a < v.size();) {
            size_t b = v.find(',', a);
            if (b == std::string::npos) b = v.size();
            std::string r = v.substr(a, b - a);
            r.erase(0, r.find_first_not_of(' '));
            r.erase(r.find_last_not_of(' ') + 1);
            bool found = false;
            for (int i = 0; i < HEIGHT_RANGES; ++i)
                if (r + " m" == HEIGHTS[i].label) bits |= 1u << i, found = true;
            if (!found) return false;
            a = b + 1;
        }
        if (!bits) return false;
        s.heights = bits;
    } else return false;
    return true;
}

std::string write_shot(const CustomShot& s) {
    const char* NL = "\r\n";
    std::string heights;
    for (int i = 0; i < HEIGHT_RANGES; ++i)
        if (s.heights & (1u << i)) {
            std::string l = HEIGHTS[i].label;
            heights += (heights.empty() ? "" : ", ") + l.substr(0, l.size() - 2);   // without " m"
        }
    return std::string("name = ") + s.name + NL + "side = " + SIDES[s.side] + NL + "offset = " + number(s.offset) + NL +
           "heights = " + heights + NL + "zoom = " + number(s.zoom) + NL + "time = " + number(s.secs) + NL +
           "passes = " + PASSES[s.pass] + NL + "used_on = " + WHERES[s.where] + NL + "shake = " + number(s.shake) + NL;
}
