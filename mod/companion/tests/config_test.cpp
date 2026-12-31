// Offline check of cameras.ini (slotconfig.h), no game needed:
//   config_test.exe <empty folder>
// Default slots, game camera choices through save and load, and files
// from older versions.
#include "../src/slotconfig.h"
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <sstream>

namespace {
const char* MIXED = "Roadside and game cameras";
int failed = 0;

void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

bool same_game_cams(const SlotConfig& a, const SlotConfig& b) {
    auto ta = a.all(), tb = b.all();
    if (ta.size() != tb.size()) return false;
    for (size_t k = 0; k < ta.size(); ++k)
        if (ta[k]->name != tb[k]->name || ta[k]->game_level != tb[k]->game_level ||
            ta[k]->game_length != tb[k]->game_length || ta[k]->game_ticks != tb[k]->game_ticks)
            return false;
    return true;
}

GameTicks ticks(std::initializer_list<const char*> names) {
    GameTicks t{};
    for (const char* n : names) t[slot_of_game_name(n)] = true;
    return t;
}

SlotConfig load_text(const std::string& path, const std::string& text, std::string& warnings) {
    std::ofstream(path, std::ios::binary) << text;
    SlotConfig c = SlotConfig::defaults();
    warnings.clear();
    c.load(path, warnings);
    return c;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: config_test <empty folder>\n"); return 2; }
    const std::string path = std::string(argv[1]) + "\\cameras.ini";
    std::string warn;
    const int close = slot_of_game_name("Car Close"), roof = slot_of_game_name("Roof");
    const GameTicks usual = ticks({"Car Close", "Car Far", "Car Close Advanced", "Car Far Advanced", "Wheel",
                                   "Wheel Advanced", "Three Quarter View", "Roof"});

    SlotConfig c = SlotConfig::defaults();
    check("defaults: new type in slot 1, Nearer Mix in 6, the game's own from 7",
          c.slot[0] == MIXED && c.slot[1] == "Roadside Random" && c.slot[5] == "Roadside Nearer Mix" && c.slot[6].empty());
    bool others = true;
    for (const CameraType& t : c.builtin)
        others = others && t.game_ticks == usual && (t.name == MIXED || t.game_level == GAME_NEVER);
    check("game cameras: the usual 8 ticked everywhere, Sometimes in the new type, else Never",
          others && c.find(MIXED)->game_level == GAME_SOMETIMES && CameraType().game_ticks == usual &&
              CameraType().game_level == GAME_NEVER);

    SlotConfig r;
    check("untouched settings survive a save", c.save(path) && r.load(path, warn) && warn.empty() && same_game_cams(c, r));

    c.find(MIXED)->game_level = GAME_OFTEN;
    c.find(MIXED)->game_ticks[close] = false;
    c.find("Roadside Random")->game_level = GAME_RARELY;
    c.find("Roadside Random")->game_ticks = {};            // nothing ticked
    c.find("Roadside Lower Mix")->game_ticks[roof] = false;   // changed, but at Never
    CameraType own = *c.find(MIXED);
    own.name = "Mine", own.builtin = own.needs_game_cams = false, own.game_level = GAME_NEVER;
    c.custom.push_back(own);
    own.name = "Mine 2", own.game_ticks = {};
    c.custom.push_back(own);
    r = SlotConfig();
    check("changed settings survive a save", c.save(path) && r.load(path, warn) && warn.empty() && same_game_cams(c, r));
    check("...an empty selection too", r.find("Roadside Random")->game_ticks == GameTicks{} &&
                                           r.find("Mine 2")->game_ticks == GameTicks{});

    // Files from before "Include game cameras" had levels.
    r = load_text(path, "[slots]\n1 = Roadside Random\n2 = game\n\n[camera type]\nname = Old\nlow = 1\ngame_cameras = 1\n"
                        "game_camera = 3, Roof\ngame_camera = 1, Helicopter\n[camera type]\nname = Plain\ngame_cameras = 1\n"
                        "[camera type]\nname = Off\ngame_cameras = 0\ngame_camera = 2, Wheel\n"
                        "[camera type]\nname = Oldest\nlow = 1\n", warn);
    check("old file: slots kept, no warnings, built-in defaults",
          warn.empty() && r.slot[0] == "Roadside Random" && r.slot[1].empty() && r.slot[5].empty() &&
              r.find(MIXED)->game_level == GAME_SOMETIMES && r.find(MIXED)->game_ticks == usual);
    check("...on = Sometimes, chosen cameras ticked", r.find("Old")->game_level == GAME_SOMETIMES &&
                                                          r.find("Old")->game_ticks == ticks({"Roof", "Helicopter"}));
    check("...on, none chosen = the usual ticks", r.find("Plain")->game_level == GAME_SOMETIMES && r.find("Plain")->game_ticks == usual);
    check("...off = Never, ticks kept", r.find("Off")->game_level == GAME_NEVER && r.find("Off")->game_ticks == ticks({"Wheel"}));
    check("...no game camera keys = Never, the usual ticks", r.find("Oldest")->game_level == GAME_NEVER && r.find("Oldest")->game_ticks == usual);
    r = load_text(path, "[built-in type]\nname = Roadside and game cameras\ngame_camera = 0, Car Close\ngame_camera = 3, Pan Across\n"
                        "[built-in type]\nname = Roadside Random\ngame_cameras = 1\ngame_camera = 2, Wheel\n", warn);
    GameTicks changed = usual;
    changed[close] = false, changed[slot_of_game_name("Pan Across")] = changed[slot_of_game_name("Helicopter")] = true;
    check("old changes to built-in types", warn.empty() && r.find(MIXED)->game_level == GAME_SOMETIMES &&
                                               r.find(MIXED)->game_ticks == changed &&
                                               r.find("Roadside Random")->game_level == GAME_SOMETIMES &&
                                               r.find("Roadside Random")->game_ticks == ticks({"Wheel"}));
    std::string old_defaults = "[built-in type]\nname = Roadside and game cameras\n";
    for (int s = 0; s < 7; ++s) old_defaults += std::string("game_camera = 2, ") + slot_game_name(s) + "\n";
    r = load_text(path, old_defaults + "game_camera = 1, Roof\ngame_camera = 1, Helicopter\n", warn);
    check("old choices as shipped = the new usual ticks (no Helicopter)", warn.empty() && r.find(MIXED)->game_ticks == usual);

    r = load_text(path, "[built-in type]\nname = Roadside and game cameras\ninclude_game_cameras = never\n"
                        "game_cameras_to_include = none\n", warn);
    check("the new type can't be without game cameras in the file either",
          warn.empty() && r.find(MIXED)->game_level == GAME_SOMETIMES && r.find(MIXED)->game_ticks == usual);
    for (int level = 0; level < GAME_LEVELS; ++level) {
        const char* words[GAME_LEVELS] = {"never", "rarely", "sometimes", "often", "mostly"};
        r = load_text(path, std::string("[camera type]\nname = X\ninclude_game_cameras = ") + words[level] + "\n", warn);
        SlotConfig again;
        check(words[level], warn.empty() && r.find("X")->game_level == level && r.save(path) && again.load(path, warn) &&
                                warn.empty() && again.find("X")->game_level == level);
    }
    r = load_text(path, "[camera type]\nname = X\ninclude_game_cameras = maybe\n", warn);
    check("unknown word: only a warning", !warn.empty() && r.find("X")->game_level == GAME_NEVER);

    // "Game camera shot length".
    for (int length = 0; length < GAME_LENGTHS; ++length) {
        const char* words[GAME_LENGTHS] = {"short", "medium", "long", "very long"};
        r = load_text(path, std::string("[camera type]\nname = X\ngame_camera_length = ") + words[length] + "\n", warn);
        SlotConfig again;
        check(words[length], warn.empty() && r.find("X")->game_length == length && r.save(path) && again.load(path, warn) &&
                                 warn.empty() && again.find("X")->game_length == length);
    }
    r = load_text(path, "[built-in type]\nname = Roadside and game cameras\ninclude_game_cameras = mostly\n"
                        "[camera type]\nname = X\ninclude_game_cameras = often\n", warn);
    check("no length in the file = Short", warn.empty() && r.find(MIXED)->game_length == GAME_SHORT &&
                                               r.find("X")->game_length == GAME_SHORT);
    r = load_text(path, "[built-in type]\nname = Roadside and game cameras\ngame_camera_length = endless\n"
                        "[camera type]\nname = X\ngame_camera_length =\n", warn);
    check("unknown length = Short, with a warning", !warn.empty() && r.find(MIXED)->game_length == GAME_SHORT &&
                                                        r.find("X")->game_length == GAME_SHORT);
    c = SlotConfig::defaults();
    c.find("Roadside Lower Mix")->game_length = GAME_VERY_LONG;   // nothing else changed, and at Never
    r = SlotConfig();
    check("built-in type with only the length changed", c.save(path) && r.load(path, warn = "") && warn.empty() &&
                                                            same_game_cams(c, r) &&
                                                            r.find("Roadside Lower Mix")->game_length == GAME_VERY_LONG);
    r = load_text(path, "[camera type]\nname = Old\ngame_cameras = 1\ngame_camera = 3, Roof\ngame_camera_length = long\n", warn);
    check("a length beside an older file's keys keeps those", warn.empty() && r.find("Old")->game_length == GAME_LONG &&
              r.find("Old")->game_level == GAME_SOMETIMES && r.find("Old")->game_ticks == ticks({"Roof"}));

    bool shaky = true;
    for (const CameraType& t : SlotConfig().builtin) shaky = shaky && t.mix.handheld == 1;
    check("handheld shots at Rarely in every built-in type", shaky);
    r = load_text(path, "[shot type]\nname = A\noffset = 0\n[shot type]\nname = B\noffset = 5\n", warn);
    check("old custom shots on the line move to 1 m, others stay",
          warn.empty() && r.find_shot("A")->offset == MIN_OFFSET && r.find_shot("B")->offset == 5);
    r = load_text(path, "[built-in type]\nname = No such type\ngame_camera = 3, Roof\n[slots]\n1 = game\n", warn);
    check("unknown built-in type: only a warning", !warn.empty() && same_game_cams(r, SlotConfig()));

    // "game" in a slot means the game's own camera: no camera type can be called that.
    check("\"game\" refused as a camera type name, \"Game\" and \"game 2\" not",
          !SlotConfig::type_name_problem("game").empty() && SlotConfig::type_name_problem("Game").empty() &&
              SlotConfig::type_name_problem("game 2").empty() && !SlotConfig::type_name_problem(" game").empty() &&
              !SlotConfig::type_name_problem("").empty());
    r = load_text(path, "[slots]\n1 = game\n2 = game 2\n3 = Game\n[camera type]\nname =  game \nlow = 1\n"
                        "[camera type]\nname = game 2\nlow = 3\n[camera type]\nname = Game\n", warn);
    check("a type called \"game\" in the file gets a free name, the others stay",
          !warn.empty() && r.custom.size() == 3 && r.find("game 3") && r.find("game 3")->mix.low == 1 && !r.find("game") &&
              r.find("game 2")->mix.low == 3 && r.slot[0].empty() && r.slot[1] == "game 2" && r.slot[2] == "Game");
    SlotConfig again;
    check("...once: saved and loaded without warnings", (warn.clear(), r.save(path)) && again.load(path, warn) && warn.empty() &&
                                                            again.find("game 3") && again.slot == r.slot);
    r = load_text(path, "[camera type]\nname = game 2\n", warn);
    check("a copy of \"game 2\" is not called \"game\"", r.unused_name("game 2") == "game 3" && r.unused_name("game") == "game 3");

    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
