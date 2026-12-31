#include "director.h"
#include "camcheck.h"
#include <cstdio>

namespace {
const double HOLD_SECS = 0.5;    // camera not ours this long -> let go (nothing is written meanwhile)
const double BEFORE_START = 2.0; // a replay can be showing from this long before the race line's start...
const double BEFORE_END = 1.0;   // ...to this long before its end: the clock may stay there in the menus after a race
const double START_SECS = 5.0;   // this long after its start still counts as its start: the replay has just opened
const double LOOK_GAP = 0.015;   // Run: look at the known cameras this often (each look is a few reads)
const double LIST_SECS = 1.0;    // the game may still be loading its cameras this long after a pick

// ms between steps while following: often, to see each new game frame at
// once (frameclock.h picks the moment to write).
const int FOLLOW_MS = 1;

bool same_pos(const Vec3& a, const Vec3& b) { return norm(a - b) < 1e-3; }
}  // namespace

std::string Director::slot_text() const {
    const CameraType* t = set_.cams.type_in(slot_);
    return "\"" + (t ? t->name : std::string("(not set)")) + "\" (slot " + std::to_string(slot_ + 1) + ")";
}

void Director::use_camera(uint64_t addr, int slot) {
    watch_.stop_search();
    cam_.attach(addr);
    slot_ = slot;
    sayf(detail_, "camera now in use: %s, at 0x%llx (%s), clock %.2f", slot_text().c_str(),
         static_cast<unsigned long long>(addr), watch_.from_trail(addr) ? "by the trail" : "by a search", time_);
    switch_.bind();
    run_since_ = -1;
    size_.new_camera();
    switch_.set_box(nullptr);
}

Director::Director(const GameProcess& g, const Settings& set, const std::vector<GameCam>& cams, Newest newest, Say say,
                   Say detail)
    : set_(set), game_cams_(cams), active_(set.style), cam_(g), watch_(g, detail), switch_(cam_, cams),
      shake_(g, detail), clock_(g), lf_(cam_, switch_, active_), say_(std::move(say)), detail_(detail),
      newest_(std::move(newest)), pace_(detail) {}

void Director::update_style() {
    const CameraType* t = set_.cams.type_in(slot_);
    // A slot given back to the game since the game started still shows
    // our marker until the game restarts: use the first built-in type.
    active_ = set_.style;
    active_.mix = t ? t->mix : builtin_types().front().mix;
    active_.vary_zoom = !t || t->builtin;
    active_.customs.clear();
    if (t)
        for (const ShotWeight& w : t->shots)
            if (const CustomShot* c = set_.cams.find_shot(w.shot)) active_.customs.push_back({*c, w.often});
    active_.game_share = t ? GAME_SHARE[t->game_level] : 0.0;
    active_.game_secs = GAME_SECS[t ? t->game_length : GAME_SHORT];
    active_.game_cams.clear();
    if (active_.game_share <= 0) return;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        if (!t->game_ticks[s]) continue;
        GameCamChoice w{slot_game_name(s), {}};
        for (int c : switch_.usable(s))
            if (switch_.can_show(c)) w.views.push_back({c, game_cams_[c].moves() ? game_cams_[c].secs() : 0.0});
        if (!w.views.empty()) active_.game_cams.push_back(w);
        else if (switch_.usable(s).empty() && state_ == State::Run && !cams_missing_) {
            say_("some game cameras can't be shown: close the game and start it again with Launch game");
            cams_missing_ = true;
        }
    }
}

int Director::step(double now) {
    update_style();
    read_clock(now);
    return state_ == State::FindCamera ? find_camera(now) : run(now);
}

void Director::use_newest_line() {
    const auto before = line_;   // until the shots have let go of it
    line_ = latest_;
    lf_.set_path(line_ && line_->timed() ? line_.get() : nullptr);
    size_.set_line(line_ ? line_->name() : std::string(), line_ ? line_->car() : 0);
    switch_.set_box(size_.box());
}

bool Director::measure_car(double now, const Vec3& p) {
    if (!switch_.on_opening()) {
        size_.left_opening();
        return false;
    }
    const bool wait = size_.on_opening(cam_.addr(), now, p, slot_opening(slot_));
    switch_.set_box(size_.box());
    update_style();   // the cameras that need the size come and go with it
    return wait;
}

void Director::announce(Follow f) {
    if (f == follow_) return;
    follow_ = f;
    switch (f) {
    case Follow::Yes: say_(("following your race line " + line_->name()).c_str()); break;
    case Follow::NotThisRace:
        say_("this replay is not your latest race (or it is between races): camera left alone");
        break;
    case Follow::NoLine:
        say_("no race line saved (run roadside.exe while racing, with Data Out on): camera left alone");
        break;
    case Follow::OldLine:
        say_("your latest race line was saved by an older roadside.exe: race again, then watch the replay");
        break;
    case Follow::NoMarker:
        say_("the mod's roadside cameras are missing: close the game and start it again with Launch game");
        break;
    case Follow::Unknown: break;
    }
}

void Director::read_clock(double now) {
    latest_ = newest_();
    have_time_ = clock_.read(time_);
    SearchPace::Place place = SearchPace::Place::Outside;
    if (latest_ && latest_->timed()) {
        const double t = time_ - latest_->clock_offset(), start = latest_->start_time();
        if (t >= start - BEFORE_START && t <= latest_->end_time() - BEFORE_END)
            place = t <= start + START_SECS ? SearchPace::Place::Start : SearchPace::Place::Within;
    }
    pace_.game_clock(now, have_time_, time_, place);
}

void Director::search(double now, CameraSearch::Kind kind) {
    if (!watch_.start_search(kind, pace_.reason()) && tell_no_search_.ok(now))
        sayf(detail_, "camera search could not start (%s)", pace_.reason().c_str());
}

int Director::find_camera(double now) {
    if (reclaim_camera()) return 0;
    uint64_t addr = 0;
    int slot = 0;
    const bool trail = follow_trail(now);
    watch_.update();
    if (!watch_.look(addr, slot)) {
        for (uint64_t a : watch_.showing_others()) size_.saw_other(a, now);
        if (!hinted_) say_("waiting: in a replay choose one of the mod's camera types and press Play");
        hinted_ = true;
        if (!pace_.driving()) {   // the line of a race is saved at its first pause
            if (!latest_) announce(Follow::NoLine);
            else if (!latest_->timed()) announce(Follow::OldLine);
        }
        const bool searching = watch_.searching(), known = watch_.knows_any();
        if (!pace_.allowed()) watch_.stop_search();
        if (!trail && pace_.due(now, searching, known)) search(now, CameraSearch::Kind::Waiting);
        // The trail's camera may not show anything yet: it does from the first pick on.
        if (!located_ && !searching && (trail || known)) {
            say_("replay camera located: ready for a pick");
            located_ = true;
        }
        return 16;
    }
    use_camera(addr, slot);
    say_(("camera found: " + slot_text()).c_str());
    use_newest_line();
    lf_.forget();
    pace_.camera_found();
    start_run();
    return 0;
}

void Director::start_run() {
    hinted_ = false;
    follow_ = Follow::Unknown;
    problem_since_ = 0;
    frames_.reset();
    state_ = State::Run;
}

// A marker scan can't see a camera that still stands at one of our spots
// (the game only puts it back at its marker on a cut), so look there too.
bool Director::reclaim_camera() {
    Vec3 p;
    if (!cam_.valid() || !cam_.pos(p) || !lf_.owns(p)) return false;
    say_("camera is still where the mod left it: carrying on");
    start_run();
    return true;
}

std::string Director::camera_problem(Vec3& p) const {
    if (!cam_.valid()) return "camera object unreadable";
    if (!cam_.pos(p)) return "camera position unreadable";
    if (same_pos(p, slot_marker(slot_)) || switch_.at_opening(p) || lf_.owns(p)) return {};
    char buf[96];
    std::snprintf(buf, sizeof buf, "camera is at %.1f %.1f %.1f", p.x, p.y, p.z);
    return buf;
}

void Director::lose_camera(const char* why) {
    if (why) say_(why);
    sayf(detail_, "camera let go: %s, at 0x%llx, clock %.2f%s", slot_text().c_str(),
         static_cast<unsigned long long>(cam_.addr()), time_, why ? "" : ": another of the mod's types was picked");
    watch_.add(cam_.addr());   // the player may well pick one of ours again
    shake_.set(false, 0, 0);
    shake_.let_go();
    state_ = State::FindCamera;
}

bool Director::look_for_new_camera(double now) {
    if (now < next_look_) return false;
    next_look_ = now + LOOK_GAP;
    const bool trail = follow_trail(now);
    const bool due = !trail && pace_.due(now, watch_.searching(), true);   // known: the one in use
    if (!pace_.allowed()) {   // no replay that we can follow: this camera is left over from one
        watch_.stop_search();
        return false;
    }
    if (due) search(now, CameraSearch::Kind::Following);
    if (!trail && !pace_.expecting(now)) return false;
    watch_.update();
    uint64_t addr = 0;
    int slot = 0;
    if (!watch_.look(addr, slot, cam_.addr())) return false;
    use_camera(addr, slot);
    say_("new replay camera (replay restarted?): following it");
    pace_.camera_found();
    lf_.forget();
    shake_.let_go();
    frames_.reset();
    problem_since_ = 0;
    return true;
}

// With the trail a pick is seen at once, perhaps before the game has loaded
// all of its camera list: looks through it again for a while.
bool Director::cameras_loading(double now) {
    if (switch_.ready()) return false;
    if (run_since_ < 0) run_since_ = now;
    if (now - run_since_ > LIST_SECS) return false;
    switch_.bind();
    return !switch_.ready();
}

int Director::run(double now) {
    const float clock = time_;
    const bool have_clock = have_time_;
    if (have_clock) last_clock_ = clock;
    if (look_for_new_camera(now)) return 16;

    Vec3 p;
    std::string problem = camera_problem(p);
    if (!problem.empty() && cam_.valid() && slot_shown(cam_.game(), cam_.addr()) >= 0) {
        lose_camera(nullptr);   // another of the mod's camera types was picked
        return 0;
    }
    if (!problem.empty()) {   // not ours (or not readable) now: never write
        if (problem_since_ == 0) problem_since_ = now;
        if (now - problem_since_ < HOLD_SECS) return 16;
        pace_.camera_lost();
        lose_camera(("not one of the mod's camera types now: waiting (" + problem + ")").c_str());
        return 100;
    }
    problem_since_ = 0;
    if (cameras_loading(now)) return 100;
    if (!switch_.ready()) { announce(Follow::NoMarker); return 100; }
    if (measure_car(now, p)) return FOLLOW_MS;   // before the first write: it replaces the position
    // A cut reset the camera.
    if (have_clock && (same_pos(p, slot_marker(slot_)) || switch_.at_opening(p))) {
        if (lf_.jumps() > 0 && tell_reset_.ok(now)) sayf(detail_, "the game reset the camera, clock %.2f", clock);
        lf_.restore(clock - (line_ ? line_->clock_offset() : 0.0));
    }

    if (!line_) { announce(Follow::NoLine); }
    else if (!line_->timed()) { announce(Follow::OldLine); }
    else if (have_clock) {
        if (!frames_.step(now, clock) && follow_ == Follow::Yes) return FOLLOW_MS;
        race_time_ = frames_.at() - line_->clock_offset();
        if (lf_.tick(now, race_time_)) {
            size_.following();
            update_shake();
            announce(Follow::Yes);
            if (lf_.jumps() != told_jump_ && tell_shot_.ok(now)) tell_shot();
            return FOLLOW_MS;
        }
        announce(Follow::NotThisRace);
    } else {
        return 16;   // clock not readable just now: keep the shot
    }
    if (latest_ != line_) use_newest_line();   // a newer race was saved since
    return 16;
}

void Director::tell_shot() {
    told_jump_ = lf_.jumps();
    const Shot& s = lf_.shot();
    sayf(detail_, "shot %d: %s%s, race time %.2f, car %.0f m along the line, %s", told_jump_, s.name().c_str(),
         s.type == Shot::Game ? " (game camera)" : "", race_time_, lf_.progress(),
         s.type == Shot::Game ? "its own zoom" : s.fov > 0 ? "wide angle"
             : s.zoom == ZOOM_CHANGE ? "zoom follows the car" : "fixed zoom");
}

// The shake records are only looked for when the camera type has handheld
// shots (may take a memory pass in the background).
void Director::update_shake() {
    double shake = lf_.jumps() > 0 ? lf_.shot().shake : 0.0;
    if (active_.has_handheld() && shake_.slot() != slot_ && !shake_missing_ && shake_.search(slot_, switch_.own_elements()) &&
        shake_.slot() != slot_) {
        say_("handheld shots have no shake: install the mod again (close the game, press Launch game)");
        shake_missing_ = true;
    }
    if (shake_.slot() == slot_)
        shake_.set(shake > 0, active_.handheld_sway * shake, active_.handheld_jitter * shake);
}

std::string Director::debug() const {
    if (state_ != State::Run) return {};
    Vec3 c = lf_.car();
    char buf[240];
    std::snprintf(buf, sizeof buf, "clock %.2f race time %.2f car %.1f %.1f %.1f progress %.0f m, %d jumps, shot %s",
                  last_clock_, race_time_, c.x, c.y, c.z, lf_.progress(), lf_.jumps(),
                  lf_.jumps() ? lf_.shot().name().c_str() : "-");
    return buf;
}
