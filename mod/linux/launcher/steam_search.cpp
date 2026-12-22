// Finding the game and its Proton (steam_search.h).
#include "steam_search.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {
const char* APP_ID = "2483190";   // Forza Horizon 6 on Steam

bool is_file(const fs::path& p) {
    std::error_code e;
    return fs::is_regular_file(p, e);
}

bool is_folder(const fs::path& p) {
    std::error_code e;
    return fs::is_directory(p, e);
}

std::string read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// The texts in quotes on one line of a Steam file.
std::vector<std::string> quoted_texts(const std::string& line) {
    std::vector<std::string> out;
    bool inside = false;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '"') {
            inside = !inside;
            if (inside) out.emplace_back();
        } else if (inside) {
            if (line[i] == '\\' && i + 1 < line.size()) ++i;
            out.back() += line[i];
        }
    }
    return out;
}

GameSetup search_steam(const std::string& steam, const std::string& proton) {
    GameSetup s;
    s.steam = steam;
    fs::path apps = fs::path(steam) / "steamapps";
    if (!is_folder(apps)) return s;
    s.found = Found::NoGame;

    std::vector<std::string> libraries = library_paths(read_file(apps / "libraryfolders.vdf"));
    libraries.insert(libraries.begin(), steam);
    for (const std::string& library : libraries) {
        fs::path in = fs::path(library) / "steamapps";
        if (!is_file(in / (std::string("appmanifest_") + APP_ID + ".acf"))) continue;
        s.compat_data = in / "compatdata" / APP_ID;
        if (!is_folder(fs::path(s.compat_data) / "pfx")) {
            s.found = Found::NeverStarted;
            continue;
        }
        std::vector<std::string> scripts;
        if (!proton.empty()) scripts.push_back(proton);
        else
            for (const std::string& dir : proton_folders(read_file(fs::path(s.compat_data) / "config_info")))
                scripts.push_back(dir + "/proton");
        if (scripts.empty()) {
            s.found = Found::NeverStarted;
            continue;
        }
        auto there = std::find_if(scripts.begin(), scripts.end(), [](const std::string& p) { return is_file(p); });
        s.proton = there == scripts.end() ? scripts.front() : *there;
        s.found = there == scripts.end() ? Found::NoProton : Found::Ok;
        return s;
    }
    return s;
}
}  // namespace

std::vector<std::string> library_paths(const std::string& vdf) {
    std::vector<std::string> out;
    std::istringstream in(vdf);
    for (std::string line; std::getline(in, line);) {
        // "path" "/folder", or in older files "1" "/folder".
        std::vector<std::string> q = quoted_texts(line);
        if (q.size() == 2 && !q[1].empty() && q[1][0] == '/') out.push_back(q[1]);
    }
    return out;
}

std::vector<std::string> proton_folders(const std::string& config_info) {
    // Some of its lines are folders inside that Proton, for example
    // /.../Proton 9.0/files/share/fonts/ ("dist" instead of "files" in some).
    std::vector<std::string> out;
    std::istringstream in(config_info);
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] != '/') continue;
        for (const char* part : {"/files/", "/dist/"}) {
            size_t at = line.rfind(part);
            if (at == std::string::npos || at == 0) continue;
            std::string dir = line.substr(0, at);
            if (std::find(out.begin(), out.end(), dir) == out.end()) out.push_back(dir);
        }
    }
    return out;
}

GameSetup find_game(const SearchOptions& o) {
    if (!o.steam.empty()) return search_steam(o.steam, o.proton);
    GameSetup best;
    for (const char* place : {"/.local/share/Steam", "/.steam/root", "/.steam/steam"}) {
        GameSetup s = search_steam(o.home + place, o.proton);
        if (s.found == Found::Ok) return s;
        if (s.found > best.found) best = s;
    }
    if (best.found == Found::NoSteam)
        for (const char* place : {"/.var/app/com.valvesoftware.Steam", "/snap/steam/common"})
            if (is_folder(o.home + place)) best.found = Found::SealedSteam;
    return best;
}
