// Undoing Proton's settings (clean_env.h). The names are those the "proton"
// script sets by itself; settings only a player makes (PROTON_LOG,
// DXVK_HUD...) stay.
#include "clean_env.h"

#include <algorithm>
#include <sstream>

namespace {
const char* PREFIXES[] = {"WINE", "STEAM_COMPAT_", "MEDIACONV_", "FEX_"};
const char* NAMES[] = {
    "LD_LIBRARY_PATH", "ORIG_LD_LIBRARY_PATH", "LD_PRELOAD",
    // Which game Steam started the mod as, if it is in Steam's list.
    "SteamAppId", "SteamGameId", "SteamOverlayGameId", "SteamClientLaunch", "SteamEnv",
    "GST_PLUGIN_SYSTEM_PATH_1_0", "ESPEAK_DATA_PATH", "NVIDIA_WINE_DLL_DIR",
    "DXVK_ENABLE_NVAPI", "DXVK_NVAPI_ALLOW_OTHER_DRIVERS", "DXVK_NVAPI_DRIVER_VERSION",
    "DXVK_LOG_LEVEL", "DXVK_NVAPI_LOG_LEVEL",
    "VKD3D_DEBUG", "VKD3D_SHADER_DEBUG", "VKD3D_CONFIG", "VKD3D_FEATURE_LEVEL",
    "PROTON_USE_XALIA", "XALIA_SUPPORTED_ONLY", "PROTON_USE_WOW64", "PROTON_VR_RUNTIME",
    "PROTON_LIMIT_RESOLUTIONS", "PROTON_LIMIT_ADDRESS_SPACE", "PROTON_SPOOF_STEAMINPUT_VIDPID",
    "PROTON_DISABLE_HIDRAW", "FNA3D_FORCE_DRIVER", "MIMALLOC_DISABLE_REDIRECT", "OPENSSL_ia32cap",
    "MESA_EXTENSION_MAX_YEAR", "__GL_ExtensionStringVersion", "__GLVND_DISALLOW_PATCHING",
};

bool is_protons(const std::string& name) {
    for (const char* p : PREFIXES)
        if (name.rfind(p, 0) == 0) return true;
    return std::find(std::begin(NAMES), std::end(NAMES), name) != std::end(NAMES);
}

bool ends_with(const std::string& s, const std::string& end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// PATH without the folder of Proton's own programs.
std::string clean_path(const std::string& path) {
    std::string out;
    std::istringstream in(path);
    for (std::string dir; std::getline(in, dir, ':');) {
        std::string d = dir;
        while (!d.empty() && d.back() == '/') d.pop_back();
        if (ends_with(d, "/files/bin") || ends_with(d, "/dist/bin")) continue;
        if (!out.empty()) out += ':';
        out += dir;
    }
    return out;
}
}  // namespace

std::vector<std::string> without_proton(const std::vector<std::string>& env) {
    const std::string kept = "ORIG_LD_LIBRARY_PATH=";   // where Proton keeps the player's own
    std::vector<std::string> out;
    for (const std::string& e : env) {
        std::string name = e.substr(0, e.find('='));
        if (e.rfind(kept, 0) == 0 && e.size() > kept.size()) out.push_back(e.substr(5));
        else if (name == "PATH") out.push_back("PATH=" + clean_path(e.substr(5)));
        else if (!is_protons(name)) out.push_back(e);
    }
    return out;
}
