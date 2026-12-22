// The camera type names in the game's replay camera menu: a loose copy of
// the UI string table (InGame.str) for each language, with the names of the
// slots the mod takes changed. Part of the installer (installer.h).
//
// Another mod may have its own InGame.str there. It is kept next to ours as
// InGame.str.before-roadside and comes back when ours is removed. Our names
// go into a copy of THAT table, so the other mod's texts keep working
// meanwhile; the game's own table (from its zip) is used if there is no
// other one, or it can't be read or lacks the slots.
//
// Which file is ours: InGame.str.roadside, next to it, lists fingerprints of
// everything the mod wrote there. It is written before the table, so after a
// crash at any point our file is still known, whatever the slots are called
// now and even if the game was updated; any other file is another mod's.
// Files from versions without this record: see
// owner_without_record().
#pragma once
#include "installer.h"
#include <string>

// `our_cams`: the mod's camera file was already in the game (before this
// install / removal touched it).
// Install the names before the camera file, and remove them after it: "our
// cameras, but no record" must only ever mean files of an old version.
// True if at least one language has the names.
bool install_names(const std::string& game, const SlotNames& slots, bool our_cams, const Report& say);
void remove_names(const std::string& game, bool our_cams, const Report& say);
