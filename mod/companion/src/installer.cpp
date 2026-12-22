// Installing / removing the mod's game files (installer.h).
#include "installer.h"
#include "camfile.h"
#include "files.h"
#include "gamedir.h"
#include "names.h"

#include <windows.h>

#include <string>
#include <vector>

namespace {
const char* CAM_FILE = "CarRelativeCams.xml";
const char* BACKUP = ".before-roadside";     // added to the name of another mod's camera file
const char* CAM_DIR = "\\mediapc\\Camera";
const char* GAME_CAMS = "GameCameras.xml";   // the game's own replay cameras, shipped with the mod

std::string read_text(const std::string& path) {
    std::vector<unsigned char> data;
    read_file(path, data);
    return std::string(data.begin(), data.end());
}

// Is the camera file at `path` one the mod wrote (any version)?
bool is_our_cam_file(const std::string& path) { return file_exists(path) && has_roadside_cams(read_text(path)); }
}  // namespace

InstallState install_state(const std::string& mod_dir) {
    InstallState st;
    st.game = find_game_folder(mod_dir);
    if (st.game.empty() || !is_game_folder(st.game)) { st.game.clear(); return st; }
    st.installed = is_our_cam_file(st.game + CAM_DIR + "\\" + CAM_FILE);
    return st;
}

bool install_mod(const std::string& game, const std::string& mod_dir, const SlotNames& slots, const Report& say) {
    std::string base = read_text(mod_dir + "\\" + GAME_CAMS);
    if (count_cams(base) <= 0) {
        say(std::string("Missing ") + GAME_CAMS + " next to the program.");
        return false;
    }
    SlotFlags ours{};
    int taken = 0;
    for (int k = 0; k < SLOT_COUNT; ++k) taken += ours[k] = !slots[k].empty();
    std::string err, text = build_cams(base, ours, err);
    if (text.empty()) { say("Could not build the camera file: " + err); return false; }
    std::string dir = game + CAM_DIR, dst = dir + "\\" + CAM_FILE;
    std::vector<unsigned char> now;
    const bool there = file_exists(dst), readable = there && read_file(dst, now);
    const std::string now_text(now.begin(), now.end());
    // Versions before 2026-12-21 wrote no marker if every slot was the game's own.
    const bool ours_before = readable && (has_roadside_cams(now_text) || now_text == base);
    const bool named = install_names(game, slots, ours_before, say);   // before the camera file (names.h)
    std::string problem;
    if (there && !ours_before && !(readable && keep_backup(dst + BACKUP, now)))
        problem = "Could not back up another mod's camera file, so it was left as it is: " + dst;
    else if (!make_dirs(dir) || !write_file(dst, std::vector<unsigned char>(text.begin(), text.end())))
        problem = "Could not write the camera file to " + dir;
    if (!problem.empty()) {
        say(problem);
        if (!ours_before) remove_names(game, false, say);   // no cameras, no names for them
        return false;
    }
    say("Camera file installed: " + std::to_string(taken) + " of " + std::to_string(SLOT_COUNT) +
        " replay camera slots show the mod's camera types, the rest the game's own.");
    return named;
}

bool uninstall_mod(const std::string& game, const Report& say) {
    std::string dst = game + CAM_DIR + "\\" + CAM_FILE, old = dst + BACKUP;
    if (!file_exists(old)) old = dst + ".before-leapfrog";   // backup made by test builds before the rename
    // Only our own camera file goes; another mod's backup comes back, unless
    // that mod or another one has put a newer file in place since.
    const bool ours = is_our_cam_file(dst);
    std::vector<unsigned char> now;
    bool ok = true;
    if (file_exists(dst) && !ours) ok = read_file(dst, now) && retire_backup(old, now);
    else if (file_exists(old)) ok = move_file(old, dst);
    else if (ours) ok = DeleteFileA(dst.c_str()) != 0;
    if (!ok) say("Could not put the camera files back as they were: " + dst);
    remove_names(game, ours, say);
    say("Roadside Camera Mod files removed from the game.");
    return true;
}
