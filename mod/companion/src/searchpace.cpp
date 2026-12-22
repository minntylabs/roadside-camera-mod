#include "searchpace.h"

void SearchPace::telemetry(bool racing, bool in_event) {
    if (racing) race_on_ = in_event;
    else if (driven_) news("drive ended");
    driven_ = racing;
}

void SearchPace::game_clock(double now, bool have, float clock, Place place) {
    if (!have) {
        if (gone_since_ < 0) gone_since_ = now;
        if (now - gone_since_ > GONE && !told_gone_) {
            place_ = Place::Outside, told_gone_ = true;
            sayf(detail_, "clock not readable (a menu or loading), last at %.2f", clock_);
        }
        return note_allowed();
    }
    if (told_gone_) told_gone_ = false, sayf(detail_, "clock readable again, at %.2f", clock);
    if (clock != clock_ || gone_since_ >= 0) moved_at_ = now;
    const bool stopped = now - moved_at_ >= STILL || (stopped_ && clock == clock_);
    if (stopped != stopped_) {
        stopped_ = stopped, news(stopped ? "clock stopped" : "clock started");
        sayf(detail_, "%s at %.2f", why_, clock);
    }
    // After the above: a Restart or a new replay says more than the clock starting.
    if (driven_) drive_clock_ = clock;
    const double back = drive_clock_ - clock;
    if (!driven_ && race_on_ &&
        ((place == Place::Start && back > JUMP_BACK) || (place != Place::Outside && back > LONGEST_REWIND)))
        race_on_ = false, news("race over, its replay opens");
    if (clock_ - clock > JUMP_BACK) {
        news("clock jumped back");
        if (tell_jump_.ok(now)) sayf(detail_, "clock jumped back from %.2f to %.2f", clock_, clock);
    }
    if (place != Place::Outside && place_ == Place::Outside) news("a replay can be showing");
    place_ = place, clock_ = clock, gone_since_ = -1;
    note_allowed();
}

void SearchPace::note_allowed() {
    if (allowed() == was_allowed_) return;
    was_allowed_ = allowed();
    if (was_allowed_) sayf(detail_, "a replay of the latest race can be showing, clock %.2f", clock_);
    else sayf(detail_, "no replay of the latest race can be showing any more (%s), clock %.2f",
              driven_ ? "the car is driven" : told_gone_ ? "no clock" : "clock outside that race", clock_);
}

void SearchPace::note_known(double now, bool known) {
    if (known) known_ = true, lost_since_ = -1;
    if (known || !known_) return;
    if (lost_since_ < 0) lost_since_ = now;
    if (now - lost_since_ > GONE) known_ = false, lost_since_ = -1, news("no known camera is left");
}

bool SearchPace::due(double now, bool searching, bool known) {
    note_known(now, known);
    if (searching) searched_at_ = now;
    if (searching || !allowed()) return false;
    if (news_) tries_ = 0, news_ = false, over_ = false;
    spare_ = false;
    if (tries_ > 0) {
        const bool more = tries_ < (known_ ? TRIES_KNOWN : TRIES);
        if (!more) note_over();
        if (!more && (known_ || stopped_)) return false;
        if (now - searched_at_ < (more ? GAPS[tries_ - 1] : SPARE_GAP)) return false;
        spare_ = !more;
    }
    if (tries_ < TRIES) ++tries_;
    searched_at_ = now;   // it may be over before the next call
    watch_until_ = now + WATCH_FOR;
    return true;
}

void SearchPace::note_over() {
    if (over_) return;
    over_ = true;
    sayf(detail_, "searches given up after %d (%s): no more until something happens%s", tries_, why_,
         known_ ? "" : ", but one every 30 s while no camera is known and the clock runs");
}

std::string SearchPace::reason() const {
    if (spare_) return "no camera known and the replay plays";
    return std::string(why_) + ", try " + std::to_string(tries_) + " of " + std::to_string(known_ ? TRIES_KNOWN : TRIES);
}
