// The mod's game files for the life of roadside.exe (modfiles.h).
#include "modfiles.h"
#include <utility>

namespace {
// Holds the lock for one scope.
struct Hold {
    explicit Hold(CRITICAL_SECTION& c) : c_(c) { EnterCriticalSection(&c_); }
    ~Hold() { LeaveCriticalSection(&c_); }
    CRITICAL_SECTION& c_;
};
}  // namespace

ModFiles::ModFiles(std::string mod_dir) : mod_dir_(std::move(mod_dir)) { InitializeCriticalSection(&lock_); }

ModFiles::~ModFiles() { DeleteCriticalSection(&lock_); }

InstallState ModFiles::state() {
    Hold h(lock_);
    return install_state(mod_dir_);
}

bool ModFiles::install(const SlotNames& slots, const Report& say) {
    Hold h(lock_);
    if (ended_) return false;
    InstallState st = install_state(mod_dir_);
    return !st.game.empty() && install_mod(st.game, mod_dir_, slots, say);
}

void ModFiles::keep_at_exit() {
    Hold h(lock_);
    ended_ = true;
}

void ModFiles::remove_at_exit(const Report& say) {
    Hold h(lock_);
    if (ended_) return;
    ended_ = true;
    InstallState st = install_state(mod_dir_);
    if (!st.game.empty()) uninstall_mod(st.game, say);
}
