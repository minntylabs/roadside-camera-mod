#include "giveway.h"

bool GiveWay::look(const FrontLook& now, uint64_t ms) {
    if (!wine_) return false;
    if (now.game_in_front && !game_before_) game_since_ = ms;
    game_before_ = now.game_in_front;
    // Just brought back, the window may be up a moment before it gets the
    // keyboard: it stays until the player has been in it and leaves again.
    if (now.minimized) used_ = false;
    else if (now.mod_in_front) used_ = true;
    return now.game_in_front && now.overlap && !now.minimized && !now.dialog && used_ && ms - game_since_ >= SETTLE_MS;
}
