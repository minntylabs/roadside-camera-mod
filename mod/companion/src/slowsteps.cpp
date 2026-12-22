#include "slowsteps.h"
#include <algorithm>

void SlowSteps::step(double now, double took, double late) {
    const bool slow = took > LIMIT || late > LIMIT;
    if (now < next_) {
        if (slow) ++more_, longest_ = std::max({longest_, took, late});
        return;
    }
    if (more_ > 0) {
        sayf(detail_, "camera held up %d more times in %.0f s, longest %.0f ms", more_, SUM_UP, longest_ * 1000);
        more_ = 0, longest_ = 0, next_ = now + SUM_UP;
    }
    if (!slow) return;
    if (took > LIMIT) sayf(detail_, "slow camera step: %.0f ms", took * 1000);
    else sayf(detail_, "camera step came %.0f ms late", late * 1000);
    next_ = now + SUM_UP;
}
