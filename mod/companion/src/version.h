// Which build of the mod this is, e.g. "v0.2.0-10-g1a2b3c4 (built Dec 22 2026
// 15:30:00)": the last release, commits since, the commit, and "-dirty" if
// the code had changes that were not committed (build.sh).
#pragma once
#include <string>

std::string mod_version();
