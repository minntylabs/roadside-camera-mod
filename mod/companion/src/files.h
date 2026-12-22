// Small file helpers for the installer (installer.cpp, names.cpp).
#pragma once
#include <string>
#include <vector>

bool file_exists(const std::string& path);
// Makes the folder and those above it; false if it isn't there afterwards.
bool make_dirs(const std::string& path);
bool read_file(const std::string& path, std::vector<unsigned char>& data);
// Written next to `path` first and then moved into place: `path` is never
// left half written, and keeps its old contents if this fails.
bool write_file(const std::string& path, const std::vector<unsigned char>& data);
// Moves `from` to `to`, replacing a file that is there.
bool move_file(const std::string& from, const std::string& to);

// Backups of another mod's file. One that makes way for a newer one is
// never overwritten or deleted: it moves to "<backup>-2", "-3"...
std::string aside_name(const std::string& backup);   // the next free one of those
// Keeps `data` as `backup`; false if that failed (then don't touch the original).
bool keep_backup(const std::string& backup, const std::vector<unsigned char>& data);
// `now`, another mod's file, stays in place: takes a backup kept earlier
// out of the way, so that it can't come back later. False if that failed.
bool retire_backup(const std::string& backup, const std::vector<unsigned char>& now);
