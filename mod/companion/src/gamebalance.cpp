#include "gamebalance.h"
#include <algorithm>
#include <cmath>

namespace {
const double LIMIT = 2.0;   // never make up for more than this many shots
const double PULL = 1.5;    // how strongly what is owed changes the odds (more: closer to the share, less random)
}

void GameBalance::set_share(double share) {
    if (share != share_) owed_ = 0;
    share_ = share;
}

void GameBalance::chosen(bool game) {
    if (share_ > 0) owed_ = std::min(std::max(owed_ + share_ - (game ? 1.0 : 0.0), -LIMIT), LIMIT);
}

bool GameBalance::pick(std::mt19937& rng) const {
    // Odds that give the share on average, moved by what is owed.
    const double odds = share_ / (1.0 - share_) * std::exp(PULL * owed_);
    return std::uniform_real_distribution<double>(0, 1)(rng) < odds / (1.0 + odds);
}
