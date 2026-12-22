#include "camsearch.h"
#include "camcheck.h"
#include "camlayout.h"
#include "slots.h"
#include <algorithm>
#include <cmath>

using namespace camlayout;

namespace {
const size_t BEFORE = size_t(-CURRENT) / 8, SPAN = size_t(CURRENT_ANIM - CURRENT) / 8;   // in values
const uint64_t HIGH_PART = uint64_t(8) << 30;   // Waiting: bytes above LOW_END per search, normally all of it

std::string shown_text(int slot) { return slot < 0 ? "none of ours" : "our slot " + std::to_string(slot + 1); }
}  // namespace

bool CameraSearch::start(DWORD pid, Kind kind, std::vector<uint64_t> known, const std::string& why) {
    if (thread_.running() || !game_.open(pid)) return false;
    known_ = std::move(known);
    at_marker_.clear();
    sayf(detail_, "camera search starts (%s), %s, cameras known: %d", why.c_str(),
         kind == Kind::Following ? "one is in use" : "waiting for a pick", int(known_.size()));
    return thread_.start([this, kind](const std::atomic<bool>& stop) { run(kind, stop); });
}

std::vector<uint64_t> CameraSearch::take() {
    std::vector<uint64_t> out;
    Lock::Hold hold(lock_);
    out.swap(found_);
    return out;
}

void CameraSearch::report(uint64_t live) {
    if (std::find(known_.begin(), known_.end(), live) != known_.end()) return;
    known_.push_back(live);
    sayf(detail_, "camera search: found a camera at 0x%llx, shows %s", static_cast<unsigned long long>(live),
         shown_text(slot_shown(game_, live)).c_str());
    Lock::Hold hold(lock_);
    found_.push_back(live);
}

// Looks through one piece of memory: reports cameras, and keeps copies of our
// markers in at_marker_.
void CameraSearch::examine(uint64_t a, const double* v, size_t n, bool in_use) {
    const double marker_x = slot_marker(0).x;   // the same for all: a quick first test (many millions of values)
    const uint64_t* q = reinterpret_cast<const uint64_t*>(v);
    for (size_t i = 0; i + SPAN < n; ++i)
        if (q[i + SPAN] == q[i] + ANIM && q[i] >= 0x10000 && q[i] % 8 == 0) {
            if (q[i + 1] < 0x10000) continue;   // the pointer to its lens (livecam.h)
            const uint64_t live = a + (i + BEFORE) * 8;
            if (std::find(known_.begin(), known_.end(), live) != known_.end()) continue;
            Vec3 at, aim;
            if (is_camera(game_, live) && (!in_use || LiveCamera(game_).view_of(live, at, aim)) &&
                (slot_shown(game_, live) >= 0 || lists_marker(game_, live))) report(live);
        }
    for (size_t i = 0; i + 2 < n; ++i)
        if (std::fabs(v[i] - marker_x) <= 1e-3 && slot_of_marker({v[i], v[i + 1], v[i + 2]}) >= 0)
            at_marker_.push_back(a + i * 8);
}

void CameraSearch::run(Kind kind, const std::atomic<bool>& stop) {
    const size_t before = known_.size();
    const ULONGLONG from = GetTickCount64();
    search(kind, stop);
    sayf(detail_, "camera search %s after %.2f s, new cameras: %d", stop ? "cancelled" : "done",
         (GetTickCount64() - from) / 1000.0, int(known_.size() - before));
}

void CameraSearch::search(Kind kind, const std::atomic<bool>& stop) {
    const bool following = kind == Kind::Following;
    auto check = [&](uint64_t a, const double* v, size_t n) {
        examine(a, v, n, following);
        return !stop;
    };
    MemScanner(game_).next(MemScanner::NO_LIMIT, check, SPAN, LOW_END);
    if (!stop) {
        if (following) high_.restart(LOW_END);
        if (!high_.next(following ? MemScanner::NO_LIMIT : HIGH_PART, check, SPAN)) high_.restart(LOW_END);
    }
    for (uint64_t a : at_marker_) {   // among ~140 copies of the marker, the live one
        if (stop) return;
        Vec3 p;
        int s = game_.get(a, p) ? slot_of_marker(p) : -1;
        if (s >= 0 && LiveCamera(game_).is_live_layout(a, slot_marker(s))) report(a);
    }
}
