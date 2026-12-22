#include "zoommix.h"
#include <algorithm>

namespace {
const double AHEAD = 2.0;   // shots: more leaves more to chance, less keeps closer to the shares
}  // namespace

ZoomKind ZoomMix::next() {
    double w[ZOOM_KINDS];   // by how far each kind is behind its share
    for (int k = 0; k < ZOOM_KINDS; ++k) w[k] = std::max(ZOOM_SHARE[k] * (shots_ + AHEAD) - used_[k], 0.0);
    double r = std::uniform_real_distribution<double>(0, w[0] + w[1] + w[2])(rng_);
    int k = 0;
    while (k < ZOOM_KINDS - 1 && r >= w[k]) r -= w[k++];
    ++shots_, ++used_[k];
    return ZoomKind(k);
}
