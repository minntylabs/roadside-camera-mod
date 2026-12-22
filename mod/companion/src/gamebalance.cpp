#include "gamebalance.h"
#include <algorithm>
#include <cmath>

namespace {
const double LIMIT = 2.0;   // never make up for more than this many shots of each kind
const double PULL = 3.0;    // how strongly what is owed changes the odds (more: closer to the share, less random)
}

void GameBalance::set_share(double share) {
    if (share != share_) owed_ = 0;
    share_ = share;
}

void GameBalance::shown(bool game, double secs) {
    if (share_ > 0) owed_ += (share_ - (game ? 1.0 : 0.0)) * secs;
}

bool GameBalance::pick(double game_secs, double other_secs, std::mt19937& rng) {
    const double limit = LIMIT * (game_secs + other_secs);
    owed_ = std::min(std::max(owed_, -limit), limit);
    // Odds that give the share on average, moved by what is owed.
    double odds = share_ / game_secs / ((1.0 - share_) / other_secs);
    odds *= std::exp(PULL * owed_ / (game_secs + other_secs));
    return std::uniform_real_distribution<double>(0, 1)(rng) < odds / (1.0 + odds);
}
