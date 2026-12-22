// Offline check of installing and removing the mod's files (installer.h),
// and that other mods' text and camera files are kept:
//   installer_test.exe <empty folder>
// Works in a made-up game folder there, never in the real game.
#include "../src/camtype.h"
#include "../src/files.h"
#include "../src/gamedir.h"
#include "../src/installer.h"
#include "../src/strtable.h"
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<unsigned char>;
using Texts = std::vector<std::pair<std::string, std::string>>;   // key, text
int failed = 0;
std::string root, game, mod, said;

void check(const char* what, bool ok) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) std::printf("      said: %s\n", said.c_str());
    failed += !ok;
}

void w16(Bytes& d, uint32_t v) { d.push_back(v & 255), d.push_back(v >> 8 & 255); }
void w32(Bytes& d, uint32_t v) { w16(d, v & 0xffff), w16(d, v >> 16); }
void add(Bytes& d, const Bytes& more) { d.insert(d.end(), more.begin(), more.end()); }

// A string table (layout: tools/mod/strtable.py).
Bytes table(const Texts& texts) {
    Bytes pairs, values, key_pairs, keys, d(130, 0);
    d[1] = 8;
    uint32_t hash = 100;
    for (const auto& t : texts) {
        w32(pairs, hash), w32(pairs, uint32_t(values.size()));
        w32(key_pairs, hash++), w32(key_pairs, uint32_t(keys.size()));
        values.insert(values.end(), t.second.c_str(), t.second.c_str() + t.second.size() + 1);
        keys.insert(keys.end(), t.first.c_str(), t.first.c_str() + t.first.size() + 1);
    }
    uint32_t pv = uint32_t(pairs.size() + values.size());
    w16(d, 2), w32(d, 140), w32(d, 152 + pv), w32(d, pv), w32(d, uint32_t(values.size())), w32(d, uint32_t(texts.size()));
    add(d, pairs), add(d, values);
    w32(d, uint32_t(key_pairs.size() + keys.size())), w32(d, uint32_t(keys.size())), w32(d, uint32_t(texts.size()));
    add(d, key_pairs), add(d, keys);
    return d;
}

// The slots' names and two other texts.
Bytes table(const std::string& hello, const std::string& slot8 = "Roof", const std::string& extra = "Extra") {
    Texts t{{"IDS_Hello", hello}, {"IDS_Extra", extra}};
    for (int s = 0; s < SLOT_COUNT; ++s) t.push_back({slot_key(s), s == 7 ? slot8 : slot_game_name(s)});
    return table(t);
}

// A zip with only InGame.str in it, stored.
Bytes zip(const Bytes& data) {
    const std::string name = "InGame.str";
    Bytes z, entry;
    w16(entry, 20), w16(entry, 0), w16(entry, 0), w32(entry, 0), w32(entry, 0);
    w32(entry, uint32_t(data.size())), w32(entry, uint32_t(data.size())), w16(entry, uint32_t(name.size())), w16(entry, 0);
    w32(z, 0x04034b50), add(z, entry), z.insert(z.end(), name.begin(), name.end()), add(z, data);
    uint32_t at = uint32_t(z.size());
    w32(z, 0x02014b50), w16(z, 20), add(z, entry), w16(z, 0), w16(z, 0), w16(z, 0), w32(z, 0), w32(z, 0);
    z.insert(z.end(), name.begin(), name.end());
    uint32_t size = uint32_t(z.size()) - at;
    w32(z, 0x06054b50), w16(z, 0), w16(z, 0), w16(z, 1), w16(z, 1), w32(z, size), w32(z, at), w16(z, 0);
    return z;
}

std::string zip_path(const char* lang) { return game + "\\media\\Stripped\\StringTables\\" + lang + ".zip"; }
std::string dir_of(const char* lang) { return game + "\\mediapc\\Stripped\\StringTables\\" + lang; }
std::string str_path(const char* lang = "EN") { return dir_of(lang) + "\\InGame.str"; }
std::string backup(const char* lang = "EN") { return str_path(lang) + ".before-roadside"; }
std::string cam_path() { return game + "\\mediapc\\Camera\\CarRelativeCams.xml"; }

bool holds(const std::string& path, const Bytes& data) {
    Bytes d;
    return read_file(path, d) && d == data;
}

// Text of `key` in the installed table, "" if there is none.
std::string shown(const char* key, const char* lang = "EN") {
    Bytes d;
    StrTable t;
    const std::string* s = read_file(str_path(lang), d) && t.parse(d) ? t.text(key) : nullptr;
    return s ? *s : "";
}

void put(const Bytes& data, const char* lang = "EN") { make_dirs(dir_of(lang)), write_file(str_path(lang), data); }

const Bytes GAME_EN = table("Hello"), GAME_DE = table("Hallo");
const char* SLOT8 = slot_key(7);

void delete_tree(const std::string& dir) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::string n = fd.cFileName, p = dir + "\\" + n;
        if (n == "." || n == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) delete_tree(p);
        else DeleteFileA(p.c_str());
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    RemoveDirectoryA(dir.c_str());
}

// An untouched game in two languages.
void new_game() {
    delete_tree(game);
    make_dirs(game + "\\media\\Stripped\\StringTables");
    write_file(zip_path("EN"), zip(GAME_EN));
    write_file(zip_path("DE"), zip(GAME_DE));
}

void say(const std::string& m) { said += m + "\n"; }

// Slot 8 shows `name`, the rest the game's own cameras.
bool install(const std::string& name) {
    SlotNames slots;
    slots[7] = name;
    said.clear();
    return install_mod(game, mod, slots, say);
}
void uninstall() { said.clear(), uninstall_mod(game, say); }

// Files a version without the record left after a crash.
void old_version(const Bytes& en, const Bytes& de) {
    install("x");   // for the camera file
    delete_tree(game + "\\mediapc\\Stripped");
    put(en), put(de, "DE");
}

bool nothing_left() { return !file_exists(game + "\\mediapc\\Stripped") && !file_exists(cam_path()); }

void no_other_mod() {
    new_game();
    check("no other mod: names in every language", install("Mine") && shown(SLOT8) == "Mine" && shown(SLOT8, "DE") == "Mine" &&
                                                       shown("IDS_Hello", "DE") == "Hallo" && !file_exists(backup()));
    uninstall();
    check("...nothing left afterwards", nothing_left());
    install("Mine"), install("Mine"), install("Other");
    check("reinstall after a crash, renamed: no backup of our own file", shown(SLOT8) == "Other" && !file_exists(backup()));
    write_file(zip_path("EN"), zip(table("Hello 2")));
    install("Third");
    check("...nor after a game update", shown("IDS_Hello") == "Hello 2" && shown(SLOT8) == "Third" && !file_exists(backup()));
    write_file(zip_path("EN"), zip(table("Hello 3")));
    uninstall();
    check("...and it is removed after one", nothing_left());
}

void other_mod() {
    const Bytes other = table("Howdy", "Top"), newer = table("Ahoy");
    new_game();
    put(other);
    check("another mod: its texts and our names", install("Mine") && shown("IDS_Hello") == "Howdy" && shown(SLOT8) == "Mine" &&
                                                      holds(backup(), other) && !file_exists(backup("DE")));
    install("Renamed");
    check("...backup kept by a reinstall after a crash", shown("IDS_Hello") == "Howdy" && shown(SLOT8) == "Renamed" && holds(backup(), other));
    install("");
    check("...a slot given back shows the other mod's name", shown(SLOT8) == "Top" && holds(backup(), other));
    uninstall();
    check("...its file is back", holds(str_path(), other) && !file_exists(backup()) && !file_exists(str_path() + ".roadside") &&
                                     !file_exists(dir_of("DE")));

    install("Mine"), put(newer), uninstall();
    check("other mod's file replaced while ours is in: the new one stays, the old one is kept aside",
          holds(str_path(), newer) && !file_exists(backup()) && holds(backup() + "-2", other));

    put(other), install("Mine"), put(newer), install("Mine");
    check("...also with a reinstall between", shown("IDS_Hello") == "Ahoy" && holds(backup(), newer) && holds(backup() + "-3", other));
    uninstall();
    check("...the newest comes back", holds(str_path(), newer));

    new_game();
    install("Mine"), put(other), uninstall();
    check("other mod added while ours is in: its file stays", holds(str_path(), other) && !file_exists(backup()));

    const Bytes only_names = table("Hello", "Top");   // changes nothing but a slot name
    new_game();
    put(only_names), install("Mine");
    check("a mod that only changes slot names is another mod too", holds(backup(), only_names));
    install("Mine 2"), uninstall();
    check("...and comes back", holds(str_path(), only_names));

    const Bytes strange{'n', 'o', ' ', 't', 'a', 'b', 'l', 'e'};
    new_game();
    put(strange);
    check("a file we can't read as a table: the game's texts meanwhile", install("Mine") && shown("IDS_Hello") == "Hello" && shown(SLOT8) == "Mine");
    uninstall();
    check("...and it comes back", holds(str_path(), strange));
}

void upgrade() {
    const std::string builtin = builtin_types()[1].name;
    new_game();
    old_version(table("Hello", builtin), table("Hallo", builtin));
    check("file of an old version: ours", install("Mine") && shown(SLOT8) == "Mine" && !file_exists(backup()) && !file_exists(backup("DE")));
    uninstall();
    check("...nothing left afterwards", nothing_left());
    old_version(table("Hello", "Own type"), table("Hallo", "Own type"));
    uninstall();
    check("...also with a player's own type, removed without an install", nothing_left());

    const Bytes before_update = table("Hello 0", builtin);
    new_game();
    old_version(before_update, table("Hallo", builtin));
    install("Mine");
    check("...from before a game update: not used, a copy kept",
          shown("IDS_Hello") == "Hello" && !file_exists(backup()) && holds(backup() + "-2", before_update));
    uninstall();
    check("...and not put back", !file_exists(str_path()));

    const Bytes other = table("Howdy", "Top");
    new_game();
    old_version(other, table("Hallo", builtin));
    install("Mine"), uninstall();
    check("another mod's file put over an old version's comes back", holds(str_path(), other) && !file_exists(dir_of("DE")));
}

// Another mod's camera file.
void camera_file() {
    auto cams = [](const std::string& group) {
        const std::string s = "<Cams NumCams=\"1\">\r\n  <Cam Group=\"" + group + "\">\r\n  </Cam>\r\n</Cams>\r\n";
        return Bytes(s.begin(), s.end());
    };
    const Bytes first = cams("7"), second = cams("8");
    const std::string kept = cam_path() + ".before-roadside";
    auto put_cams = [](const Bytes& d) { make_dirs(game + "\\mediapc\\Camera"), write_file(cam_path(), d); };
    new_game();
    put_cams(first);
    check("another mod's camera file: backed up", install("Mine") && holds(kept, first) && !holds(cam_path(), first));
    install("Mine 2");
    check("...backup kept by a reinstall after a crash", holds(kept, first));
    put_cams(second), install("Mine");
    check("a second mod's camera file while the first one's backup is there: both kept", holds(kept, second) && holds(kept + "-2", first));
    uninstall();
    check("...the newest comes back", holds(cam_path(), second) && !file_exists(kept));
    install("Mine"), put_cams(first), uninstall();
    check("camera file replaced while ours is in: the new one stays, the old one is kept aside",
          holds(cam_path(), first) && !file_exists(kept) && holds(kept + "-3", second));

    new_game();
    put_cams(first);
    make_dirs(kept + ".roadside-tmp");   // in the way of writing the backup
    check("camera file backup fails: file left, the problem said, no names",
          !install("Mine") && holds(cam_path(), first) && said.find("Could not back up") != std::string::npos && !file_exists(dir_of("EN")));
    uninstall();
    check("...and still there after removal", holds(cam_path(), first));

    new_game();
    install(""), install("");
    check("every slot the game's own: our camera file is not taken for another mod's", !file_exists(kept));
    uninstall();
    check("...and it is removed", nothing_left());
    Bytes game_cams;
    read_file(mod + "\\GameCameras.xml", game_cams);
    put_cams(game_cams), install("Mine");
    check("...nor one of an old version, without a marker", !file_exists(kept));
}

void failures() {
    const Bytes other = table("Howdy");
    new_game();
    put(other);
    make_dirs(backup() + ".roadside-tmp");   // in the way of writing the backup
    bool ok = install("Mine");
    check("backup fails: the other mod's file is left, the problem said, other languages done",
          ok && holds(str_path(), other) && shown(SLOT8, "DE") == "Mine" && said.find("could not back up") != std::string::npos);
    uninstall();
    check("...and still there after removal", holds(str_path(), other));

    new_game();
    write_file(zip_path("DE"), Bytes{1, 2, 3});
    check("one language's zip is broken: the others are done", install("Mine") && shown(SLOT8) == "Mine" && !file_exists(str_path("DE")));

    new_game();
    put(other);
    make_dirs(cam_path());   // a folder in the way of the camera file
    check("no camera file: names taken out again", !install("Mine") && holds(str_path(), other) && !file_exists(dir_of("DE")));
}

// The folder chosen with Locate game (gamedir.h).
void located() {
    const std::string dir = root + "\\my games\\fh6", exe = dir + "\\forzahorizon6.exe";
    check("located: nothing kept yet", saved_game_folder(mod).empty());
    make_dirs(dir);
    write_file(exe, Bytes{1});
    check("located: kept and read back", save_game_folder(mod, dir) && saved_game_folder(mod) == dir);
    DeleteFileA(exe.c_str());
    check("located: forgotten if the game is gone", saved_game_folder(mod).empty());
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: installer_test <empty folder>\n"); return 2; }
    root = argv[1], game = root + "\\game", mod = root + "\\mod";
    make_dirs(mod);
    const std::string cams = "<Cams NumCams=\"1\">\r\n  <Cam Version=\"3\" Group=\"12\">\r\n  </Cam>\r\n</Cams>\r\n";
    write_file(mod + "\\GameCameras.xml", Bytes(cams.begin(), cams.end()));
    no_other_mod();
    other_mod();
    upgrade();
    camera_file();
    failures();
    located();
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
