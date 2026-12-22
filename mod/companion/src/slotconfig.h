// What each of the game's 15 replay camera slots shows, the player's own
// camera types and custom shot types, and which game cameras the built-in
// camera types mix in; kept in cameras.ini next to roadside.exe (the
// settings window rewrites it).
#pragma once
#include "camtype.h"
#include "installer.h"
#include "shottype.h"
#include "slots.h"
#include <array>
#include <string>
#include <vector>

class SlotConfig {
public:
    // Slot n shows camera type slot[n]; "" = the game's own camera.
    std::array<std::string, SLOT_COUNT> slot;
    // The built-in types, with the player's choice of game cameras.
    std::vector<CameraType> builtin = builtin_types();
    std::vector<CameraType> custom;   // the player's own types
    std::vector<CustomShot> shots;    // the player's own shot types

    // Default slots: the built-in types first, in order, the rest the game's own.
    static SlotConfig defaults();

    // Built-in or custom type called `name`, or nullptr.
    const CameraType* find(const std::string& name) const;
    CameraType* find(const std::string& name);
    // Every type: built-in first, then the player's own.
    std::vector<const CameraType*> all() const;
    // Camera type shown in `slot`, or nullptr (the game's own camera).
    const CameraType* type_in(int slot) const;
    // Is camera type `name` shown in any slot?
    bool in_slot(const std::string& name) const;
    // Names for the installer: "" where the game's own camera stays.
    SlotNames names() const;

    // Changes to the player's own types; slots follow renames and
    // deleted types' slots go back to the game's own camera. False if
    // there is no such custom type.
    bool rename(const std::string& from, const std::string& to);
    bool remove(const std::string& name);
    // Why a camera type can't be called `name` ("" if it can): name_problem()
    // or the word cameras.ini uses for the game's own camera. Names already
    // taken are not looked at.
    static std::string type_name_problem(const std::string& name);
    // A free name for a new type based on `base`: `base` itself if free and
    // usable, else "base 2", "base 3"... (a number already ending `base` is
    // replaced).
    std::string unused_name(const std::string& base) const;

    // Custom shot types: find by name, and changes that camera types
    // follow (renamed / deleted shot types in every type's list).
    const CustomShot* find_shot(const std::string& name) const;
    bool rename_shot(const std::string& from, const std::string& to);
    bool remove_shot(const std::string& name);
    std::string unused_shot_name(const std::string& base) const;

    // Loads `path`; false if it can't be read (contents unchanged then).
    // Problems are appended to `warnings`; unknown types in slots are
    // dropped (game's own camera).
    bool load(const std::string& path, std::string& warnings);
    bool save(const std::string& path) const;
};
