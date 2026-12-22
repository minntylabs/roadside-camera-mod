#include "camcheck.h"
#include "camlayout.h"
#include "slots.h"

using namespace camlayout;

bool is_camera(const GameProcess& g, uint64_t live) {
    uint64_t e = 0, anim = 0;
    return g.get(live + CURRENT, e) && e && g.get(live + CURRENT_ANIM, anim) && anim == e + ANIM &&
           LiveCamera(g, live).valid();
}

bool shown_key(const GameProcess& g, uint64_t live, Vec3& key) {
    uint64_t e = 0, anim = 0, keys = 0;
    float k[3];
    if (!g.get(live + CURRENT, e) || !e || !g.get(live + CURRENT_ANIM, anim) || anim != e + ANIM ||
        !g.get(e + KEYS, keys) || !keys || !g.read(keys, k, sizeof k))
        return false;
    key = {k[0], k[1], k[2]};
    return true;
}

bool lists_marker(const GameProcess& g, uint64_t live) {
    uint64_t e = 0, own = 0;
    float key[3];
    // The camera on screen has a key itself: most lookalikes fail here, and
    // walking the list for each would take 0.1 s in places.
    if (!g.get(live + CURRENT, e) || !g.get(e + KEYS, own) || !own || !g.read(own, key, sizeof key)) return false;
    for (int n = 0; n <= 2 * REACH; ++n) {   // 0, 1, -1, 2, -2, ...
        uint64_t keys = 0;
        float p[3];
        int64_t k = n % 2 ? (n + 1) / 2 : -(n / 2);
        if (g.get(e + k * ELEMENT + KEYS, keys) && keys && g.read(keys, p, sizeof p) &&
            slot_of_marker({p[0], p[1], p[2]}) >= 0)
            return true;
    }
    return false;
}

int slot_shown(const GameProcess& g, uint64_t live) {
    Vec3 p;
    if (!g.get(live, p)) return -1;
    if (!is_near_car(p)) return slot_of_marker(p);
    return shown_key(g, live, p) ? slot_of_opening(p) : -1;
}
