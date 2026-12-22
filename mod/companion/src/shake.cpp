#include "shake.h"
#include "camlayout.h"
#include <algorithm>

namespace {
// Offsets from ShakyCamParams.Freq1 (float32 fields in XML order; the
// <Cam> flags sit before the record's shake numbers).
const int64_t SCALE1 = 4, FREQ2 = 8, SCALE2 = 12, PITCH = 16, ANGVEL0 = 24;
const int64_t SHAKE_ON = -0x108;   // byte: CameraManShakeOn
const int64_t OVERRIDE = -0x104;   // byte: OverrideShakyCamParams
}  // namespace

uint64_t shake_record_of_tag(uint64_t tag_addr) { return tag_addr - ANGVEL0; }

bool is_shake_record(const GameProcess& g, uint64_t rec, int slot) {
    float freq1 = 0, freq2 = 0, pitch = 0, tag = 0;
    uint8_t over = 0;
    return g.get(rec, freq1) && g.get(rec + FREQ2, freq2) && g.get(rec + PITCH, pitch) && g.get(rec + ANGVEL0, tag) &&
           g.get(rec + OVERRIDE, over) && freq1 == SHAKE_FREQ1 && freq2 == SHAKE_FREQ2 && pitch == SHAKE_PITCH &&
           tag == shake_tag(slot) && over == 1;
}

bool Shake::still_there(int slot) const {
    const std::vector<uint64_t>& recs = recs_[slot];
    return !recs.empty() &&
           std::all_of(recs.begin(), recs.end(), [&](uint64_t a) { return is_shake_record(g_, a, slot); });
}

// Takes the records from the camera list; false unless every camera has its own there.
bool Shake::in_list(int slot, const std::vector<uint64_t>& elements) {
    if (elements.empty()) return false;
    std::vector<uint64_t> recs;
    for (uint64_t e : elements) {
        const uint64_t rec = e + camlayout::SHAKE;
        if (is_shake_record(g_, rec, slot)) {
            recs.push_back(rec);
            continue;
        }
        if (!told_list_fails_)
            sayf(detail_, "SHAKE RECORDS NOT IN THE CAMERA LIST: none for slot %d at 0x%llx. Searching the memory instead. "
                 "If this happens in every replay, a game update has probably moved them (camlayout.h)", slot + 1,
                 static_cast<unsigned long long>(rec));
        told_list_fails_ = true;
        return false;
    }
    if (recs != recs_[slot]) sayf(detail_, "shake records for slot %d: %d in the camera list", slot + 1, int(recs.size()));
    recs_[slot] = std::move(recs);
    return true;
}

bool Shake::search(int slot, const std::vector<uint64_t>& elements) {
    if (search_.slot() != slot) {
        let_go();
        if (in_list(slot, elements) || still_there(slot)) return slot_ = slot, true;
        search_.start(g_.pid(), slot, recs_[slot].empty() ? "none known yet" : "those known are gone");
        return false;
    }
    if (!search_.take(recs_[slot])) return false;
    if (!recs_[slot].empty()) slot_ = slot;
    return true;
}

void Shake::set(bool on, double scale1, double scale2) {
    if (slot_ < 0 || (on_ == int(on) && s1_ == scale1 && s2_ == scale2)) return;
    for (uint64_t a : recs_[slot_]) {
        if (!is_shake_record(g_, a, slot_)) continue;   // the game has moved on: not ours to write
        g_.put(a + SCALE1, float(scale1));
        g_.put(a + SCALE2, float(scale2));
        g_.put(a + SHAKE_ON, uint8_t(on));
    }
    on_ = on, s1_ = scale1, s2_ = scale2;
}
