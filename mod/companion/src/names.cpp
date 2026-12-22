#include "names.h"
#include "camtype.h"
#include "files.h"
#include "strtable.h"
#include "zipread.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
const char* STR_ZIPS = "\\media\\Stripped\\StringTables";
const char* STR_OUT = "\\mediapc\\Stripped\\StringTables";
const char* STR_FILE = "InGame.str";

using Bytes = std::vector<unsigned char>;

// Player-typed text (Windows ANSI code page) -> UTF-8 for the game's tables.
std::string to_utf8(const std::string& ansi) {
    int n = MultiByteToWideChar(CP_ACP, 0, ansi.c_str(), -1, nullptr, 0);
    if (n <= 0) return ansi;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, ansi.c_str(), -1, &w[0], n);
    int m = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(m, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], m, nullptr, nullptr);
    out.resize(m > 0 ? m - 1 : 0);
    return out;
}

// Files or folders matching `pattern`, without "." and "..".
std::vector<std::string> list(const std::string& pattern) {
    std::vector<std::string> names;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return names;
    do {
        std::string n = fd.cFileName;
        if (n != "." && n != "..") names.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return names;
}

// Size and FNV-1a hash, as one line of the record.
std::string fingerprint(const Bytes& data) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : data) h = (h ^ c) * 1099511628211ull;
    char buf[64];
    std::snprintf(buf, sizeof buf, "%lu %08lx%08lx\r\n", (unsigned long)data.size(), (unsigned long)(h >> 32),
                  (unsigned long)(h & 0xffffffff));
    return buf;
}

bool has_all_slots(const StrTable& t) {
    for (int k = 0; k < SLOT_COUNT; ++k)
        if (!t.text(slot_key(k))) return false;
    return true;
}

// Is `a` the same table as `b`, apart from the slots' names?
bool same_but_slots(StrTable a, StrTable b) {
    for (int k = 0; k < SLOT_COUNT; ++k) a.set_text(slot_key(k), ""), b.set_text(slot_key(k), "");
    return a.build() == b.build();
}

// Who wrote the loose table. MaybeUs: an old version of the mod before a
// game update, or another mod that built on our file: not used any more,
// but kept under another name.
enum class Owner { Nobody, Us, MaybeUs, AnotherMod };

// One language's loose string table and the files we keep next to it.
class NameFile {
public:
    NameFile(const std::string& game, const std::string& lang)
        : zip_(game + STR_ZIPS + "\\" + lang + ".zip"), dir_(game + STR_OUT + "\\" + lang),
          file_(dir_ + "\\" + STR_FILE), record_(file_ + ".roadside"), backup_(file_ + ".before-roadside") {}

    // Both return what went wrong, "" if nothing did.
    std::string install(const SlotNames& slots, bool our_cams) const;
    std::string remove(bool our_cams) const;

private:
    Owner owner(const Bytes& data, bool our_cams) const;
    Owner owner_without_record(const Bytes& data, bool our_cams) const;
    bool game_table(StrTable& t, std::string& err) const;
    bool add_to_record(const std::string& lines) const;

    std::string zip_, dir_, file_, record_, backup_;
};

bool NameFile::game_table(StrTable& t, std::string& err) const {
    Bytes data;
    if (!zip_extract(zip_, STR_FILE, data, err)) return false;
    if (t.parse(data)) return true;
    err = "the game's text table has an unknown layout";
    return false;
}

Owner NameFile::owner(const Bytes& data, bool our_cams) const {
    if (!file_exists(record_)) return owner_without_record(data, our_cams);
    Bytes r;
    bool listed = read_file(record_, r) && std::string(r.begin(), r.end()).find(fingerprint(data)) != std::string::npos;
    return listed ? Owner::Us : Owner::AnotherMod;
}

// Versions before the record wrote the game's own table with other slot
// names, and left it only after a crash, together with our camera file.
// Another mod may also have changed nothing but slot names, so that alone
// is not enough: our camera file or a built-in type's name must be there too.
Owner NameFile::owner_without_record(const Bytes& data, bool our_cams) const {
    StrTable t, own;
    if (!t.parse(data)) return Owner::AnotherMod;
    bool our_name = false;
    for (int k = 0; k < SLOT_COUNT; ++k)
        for (const CameraType& b : builtin_types())
            if (const std::string* s = t.text(slot_key(k)); s && *s == b.name) our_name = true;
    if (!our_name && !our_cams) return Owner::AnotherMod;
    std::string err;
    if (game_table(own, err) && same_but_slots(t, own)) return Owner::Us;
    return our_name && our_cams ? Owner::MaybeUs : Owner::AnotherMod;
}

bool NameFile::add_to_record(const std::string& lines) const {
    Bytes r;
    if (file_exists(record_) && !read_file(record_, r)) return false;
    r.insert(r.end(), lines.begin(), lines.end());
    return write_file(record_, r);
}

std::string NameFile::install(const SlotNames& slots, bool our_cams) const {
    Bytes now, other;
    Owner who = Owner::Nobody;
    if (file_exists(file_)) {
        if (!read_file(file_, now)) return "could not read " + file_;
        who = owner(now, our_cams);
    }
    if (who == Owner::AnotherMod) other = now;
    else if (file_exists(backup_) && !read_file(backup_, other)) return "could not read " + backup_;

    StrTable t;
    if (!t.parse(other) || !has_all_slots(t)) {
        std::string err;
        t = StrTable();
        if (!game_table(t, err)) return err;
    }
    for (int k = 0; k < SLOT_COUNT; ++k)
        if (!slots[k].empty() && !t.set_text(slot_key(k), to_utf8(slots[k]))) return "the game's text table lacks a slot";
    const Bytes made = t.build();

    if (who == Owner::MaybeUs && !write_file(aside_name(backup_), now)) return "could not keep a copy of " + file_;
    // The record before the table (names.h). It also lists our file that is
    // there now, in case the program ends before the new one is in place.
    const bool ours = who == Owner::Us || who == Owner::MaybeUs;
    if (!make_dirs(dir_) || !add_to_record((ours ? fingerprint(now) : "") + fingerprint(made)))
        return "could not write to " + dir_;
    if (who == Owner::AnotherMod && !keep_backup(backup_, now)) return "could not back up another mod's " + file_ + ": left as it is";
    return write_file(file_, made) ? "" : "could not write " + file_;
}

std::string NameFile::remove(bool our_cams) const {
    const bool kept = file_exists(backup_);
    Owner who = Owner::Nobody;
    Bytes now;
    if (file_exists(file_)) {
        if (!read_file(file_, now)) return "could not read " + file_;
        who = owner(now, our_cams);
    }
    if (who == Owner::AnotherMod) {
        if (!retire_backup(backup_, now)) return "could not rename " + backup_;   // its file stays
    } else {
        if (who == Owner::MaybeUs && !move_file(file_, aside_name(backup_))) return "could not rename " + file_;
        if (kept && !move_file(backup_, file_)) return "could not put back " + backup_;
        if (!kept && who == Owner::Us && !DeleteFileA(file_.c_str())) return "could not delete " + file_;
    }
    DeleteFileA(record_.c_str());
    RemoveDirectoryA(dir_.c_str());   // only if now empty
    return {};
}
}  // namespace

bool install_names(const std::string& game, const SlotNames& slots, bool our_cams, const Report& say) {
    const auto zips = list(game + STR_ZIPS + "\\*.zip");
    int done = 0;
    for (const std::string& zip : zips) {
        std::string lang = zip.substr(0, zip.size() - 4), problem = NameFile(game, lang).install(slots, our_cams);
        if (problem.empty()) ++done;
        else say("  " + lang + ": camera types not renamed (" + problem + ")");
    }
    say("Camera type names written in " + std::to_string(done) + " of " + std::to_string(zips.size()) + " languages.");
    return done > 0;
}

void remove_names(const std::string& game, bool our_cams, const Report& say) {
    for (const std::string& lang : list(game + STR_OUT + "\\*")) {
        std::string problem = NameFile(game, lang).remove(our_cams);
        if (!problem.empty()) say("  " + lang + ": " + problem);
    }
    // The folders too if now empty (RemoveDirectory leaves any others).
    RemoveDirectoryA((game + STR_OUT).c_str());
    RemoveDirectoryA((game + "\\mediapc\\Stripped").c_str());
}
