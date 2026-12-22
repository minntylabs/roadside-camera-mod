// Handheld shots: the game's own camera-operator shake on a slot's marker
// camera (README "Handheld shake test"). The installed marker carries its
// own <ShakyCamParams> (camfile.cpp) with the shake switched off and an
// unused value unique to the slot (shake_tag); the game keeps a record per
// camera, in its camera list, so the mod knows where they are once it knows
// the list; as a backup it finds them by that value. It switches the shake
// on / sets its strength live, with immediate effect.
#pragma once
#include "gameproc.h"
#include "shakesearch.h"
#include "slots.h"
#include <array>
#include <cstdint>
#include <vector>

// Numbers written into every marker camera's <ShakyCamParams>. Freq1 /
// Freq2 are the shake's speeds; the strengths (Scale1 / Scale2) come from
// roadside.ini at run time.
constexpr float SHAKE_FREQ1 = 0.413f, SHAKE_FREQ2 = 1.317f, SHAKE_PITCH = 0.7f;
// AngVelModAngVel0 of `slot`'s marker (unused: CameraManShakeAngVelModOn
// is 0): exact in float32 and found nowhere else in the game's file.
inline float shake_tag(int slot) { return 31.25f + float(slot); }

// A record is known by the address of its Freq1.
uint64_t shake_record_of_tag(uint64_t tag_addr);
// Is there (still) a record of `slot` at `rec`?
bool is_shake_record(const GameProcess& g, uint64_t rec, int slot);

class Shake {
public:
    explicit Shake(const GameProcess& g, Say detail = {}) : g_(g), detail_(detail), search_(std::move(detail)) {}
    // Looks for the shake records of `slot`'s cameras; call until it is true,
    // it never waits. True at once if they are in the camera list, where
    // `elements` are the slot's cameras (CamSwitch::own_elements), or if they
    // were found before and are still there; else they are searched for in the
    // background (shakesearch.h).
    // True when done: slot() is `slot` then, or -1 if there are none (e.g. the
    // camera file was installed by an older version).
    bool search(int slot, const std::vector<uint64_t>& elements = {});
    int slot() const { return slot_; }
    // Switches the shake on (with strengths `scale1` slow sway, `scale2`
    // fast jitter) or off, in every copy. Only writes on change, and only
    // where the record still is.
    void set(bool on, double scale1, double scale2);
    // The camera is lost or another: call search() again before set(). What
    // was found is remembered, for as long as this object lives (as long as
    // the game runs, engine.cpp).
    void let_go() { search_.cancel(), slot_ = -1, on_ = -1; }

private:
    bool still_there(int slot) const;
    bool in_list(int slot, const std::vector<uint64_t>& elements);
    const GameProcess& g_;
    const Say detail_;
    bool told_list_fails_ = false;
    std::array<std::vector<uint64_t>, SLOT_COUNT> recs_;   // per slot: address of Freq1 in each record
    ShakeSearch search_;
    int slot_ = -1;
    int on_ = -1;                  // last written state (-1 unknown)
    double s1_ = -1, s2_ = -1;
};
