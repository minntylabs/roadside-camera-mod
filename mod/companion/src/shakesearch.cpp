#include "shakesearch.h"
#include "memscan.h"
#include "shake.h"

bool ShakeSearch::start(DWORD pid, int slot, const char* why) {
    if (thread_.running()) return false;
    found_.clear();
    if (!game_.open(pid)) return false;
    sayf(detail_, "shake search %d starts for slot %d (%s)", ++count_, slot + 1, why);
    if (!thread_.start([this, slot](const std::atomic<bool>& stop) { run(slot, stop); })) return false;
    slot_ = slot;
    return true;
}

bool ShakeSearch::take(std::vector<uint64_t>& found) {
    if (slot_ < 0 || thread_.running()) return false;
    slot_ = -1;
    found.swap(found_);
    return true;
}

void ShakeSearch::cancel() {
    thread_.cancel();
    slot_ = -1;
}

void ShakeSearch::run(int slot, const std::atomic<bool>& stop) {
    const ULONGLONG from = GetTickCount64();
    const float tag = shake_tag(slot);
    std::vector<uint64_t> hits;
    // No overlap: a tag is never cut, and the rest of the record is read below.
    for_each_chunk(game_, [&](uint64_t addr, const double* v, size_t n) {
        const float* f = reinterpret_cast<const float*>(v);
        for (size_t i = 0; i < 2 * n; ++i)
            if (f[i] == tag) hits.push_back(shake_record_of_tag(addr + 4 * i));
        return !stop;
    }, 0);
    for (uint64_t a : hits)
        if (!stop && is_shake_record(game_, a, slot)) found_.push_back(a);
    sayf(detail_, "shake search for slot %d %s after %.2f s, records found: %d", slot + 1, stop ? "cancelled" : "done",
         (GetTickCount64() - from) / 1000.0, int(found_.size()));
}
