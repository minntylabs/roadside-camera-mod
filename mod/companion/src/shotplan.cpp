#include "shotplan.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
const double BEND = 0.25;       // heading change (rad) over +-40 m: a bend
const double GENTLE = 0.08;     // less than this: straight
const double REPEAT = 0.3;      // weight factor for the same type as the last shot
const double SIGHT_STEP = 5.0;  // m between line points checked for the line of sight
const double CAND_STEP = 10.0;  // m between long-lens camera places tried
const double NEVER_GAP = 30.0;  // m: custom "never passes" shots end at least this far from the camera

const double GAME_LEAST = 3.0;  // s: a moving game camera's shot ends with its movement, but lasts at least this long
const double OPEN_SECS = 1.2, OPEN_MIN = 15.0, OPEN_MAX = 45.0;   // s, m: how far ahead of the car the opening shot stands
const double LEAST_SECS = 2.5;   // s: a shot that had to be changed lasts at least this long...
const double AWAY_SECS = 1.0;    // ...and shows the car driving away for this long
const double CUT_BEFORE = 0.2;   // s: cut this long before the car is lost
const double NEARER[] = {1.0, 0.85, 0.7, 0.55, 0.4, 0.3, 0.2, 0.12};   // other spots tried: this share of the way ahead...
const double NEAREST = 30.0;     // ...but not nearer than this (m)...
const double HIGHEST = 4.0, HIGHER[] = {0, 1.5, 2.8, HIGHEST};   // ...and this much higher (m)
const double LOW_HIGHER[] = {0, 0.25, 0.5};                 // ...or this much for low shots, which stay low (m)
const double LENS_LEAST = 0.6;   // long lens: at least this share of long_min away
const double PAST[] = {8.0, 3.0};   // m: how far the car is past the camera in a shot that starts so
const double PAST_SECS = 6.0;    // s: ...and how long that shows it at most
const double BUILTIN_SECS = 6.0;   // s: about how long a medium built-in shot lasts

enum Family { FRoadside, FLow, FHigh, FLong, FHand, NFAMILY };

// The longest a shot of game camera `v` may last (s).
double game_limit(const GameCamChoice::View& v) {
    return v.secs > 0 ? std::max(v.secs, GAME_LEAST) : std::numeric_limits<double>::infinity();
}

// The average of a random time in `r` that is cut off at `limit`.
double average_secs(const SecsRange& r, double limit) {
    if (limit >= r.max) return (r.min + r.max) / 2;
    if (limit <= r.min) return limit;
    return ((limit * limit - r.min * r.min) / 2 + limit * (r.max - limit)) / (r.max - r.min);
}

// Distance from `p` to the segment a-b.
double seg_dist(Vec3 p, Vec3 a, Vec3 b) {
    Vec3 ab = b - a;
    double len2 = dot(ab, ab), k = len2 > 0 ? dot(p - a, ab) / len2 : 0.0;
    k = std::min(std::max(k, 0.0), 1.0);
    return norm(p - (a + ab * k));
}
}  // namespace

const char* shot_name(int t) {
    switch (Shot::Type(t)) {
    case Shot::Roadside: return "roadside";
    case Shot::Low: return "low";
    case Shot::High: return "high";
    case Shot::LongLens: return "long lens";
    case Shot::Handheld: return "handheld";
    case Shot::Custom: return "custom";
    case Shot::Game: return "game camera";
    }
    return "?";
}

double shot_zoom(const ShotMix& m, Shot::Type t) {
    switch (t) {
    case Shot::Roadside: return m.zoom_roadside;
    case Shot::Low: return m.zoom_low;
    case Shot::High: return m.zoom_high;
    case Shot::LongLens: return m.zoom_long_lens;
    case Shot::Handheld: return m.zoom_handheld;
    case Shot::Custom:
    case Shot::Game: break;
    }
    return ZOOM_CHANGE;
}

const char* length_name(Shot::Length l) {
    return l == Shot::Short ? "short" : l == Shot::Long ? "long" : "medium";
}

ShotPlanner::Shape ShotPlanner::shape_at(double s) const {
    double t = std::fabs(path_.turn(s));
    return t > BEND ? Shape::Bend : t < GENTLE ? Shape::Straight : Shape::Gentle;
}

int ShotPlanner::outside(double s) {
    double turn = path_.turn(s);
    if (std::fabs(turn) > BEND) return turn > 0 ? -1 : 1;
    alt_side_ = -alt_side_;
    return alt_side_;
}

double ShotPlanner::straight_end(double prog) const {
    double hi = std::min(prog + s_.long_max, path_.length()), lo = prog + s_.long_min;
    Vec3 car = path_.point(prog);
    for (double cand = hi; cand >= lo; cand -= CAND_STEP) {
        Vec3 cam = path_.point(cand);
        cam.y += s_.height;
        bool clear = true;
        for (double s = prog + SIGHT_STEP; s < cand && clear; s += SIGHT_STEP)
            clear = seg_dist(path_.point(s), car, cam) <= s_.long_bend;
        cam.y += HIGHEST;   // it may be raised to see over a rise
        if (clear && view_.clear(cam, cand, prog, car)) return cand;
    }
    return 0;
}

bool ShotPlanner::make_long_lens(double prog, double t, double scale, double max_secs, Choice& out) {
    const double furthest = straight_end(prog);
    if (furthest <= 0) return false;
    const Shot shot = make(Shot::LongLens, furthest, scale);
    const double side = side_of(shot), up = shot.pos.y - path_.point(furthest).y;
    for (double spot = furthest; spot >= prog + s_.long_min * LENS_LEAST; spot -= CAND_STEP)
        for (double higher : HIGHER)
            for (double x : {side, -side}) {
                out = judge(moved(shot, spot, x, up + higher), t, max_secs, true);
                if (out.fit == Fit::Clear) return true;
            }
    return false;
}

double ShotPlanner::low_spot(double prog, double lead) const {
    for (double nearer : NEARER)
        if (lead * nearer >= std::min(NEAREST, lead) && shape_at(prog + lead * nearer) != Shape::Bend) return prog + lead * nearer;
    return 0;
}

Shot::Length ShotPlanner::pick_length() {
    double w[3] = {std::max(s_.mix.time_short, 0.0), std::max(s_.mix.time_medium, 0.0),
                   std::max(s_.mix.time_long, 0.0)};
    double total = w[0] + w[1] + w[2];
    if (total <= 0) return Shot::Medium;
    double r = std::uniform_real_distribution<double>(0, total)(rng_);
    return r < w[0] ? Shot::Short : r < w[0] + w[1] ? Shot::Medium : Shot::Long;
}

double ShotPlanner::scale_of(Shot::Length l) const {
    return l == Shot::Short ? s_.short_scale : l == Shot::Long ? s_.long_scale : 1.0;
}

Shot ShotPlanner::make(Shot::Type t, double spot_s, double scale) {
    const double dist = s_.mix.distance, tall = s_.mix.height;
    double side = 0, up = s_.height * tall;
    switch (t) {
    case Shot::Roadside:
    case Shot::Handheld: side = s_.side * dist * outside(spot_s); break;
    case Shot::Low: side = s_.low_side * dist * outside(spot_s), up = s_.low_above_road - s_.car_above_road; break;
    case Shot::High:
        side = s_.high_side * dist * outside(spot_s);
        up = tall * std::uniform_real_distribution<double>(s_.high_min, std::max(s_.high_min, s_.high_max))(rng_);
        break;
    case Shot::LongLens: side = s_.long_side * outside(spot_s); break;
    case Shot::Custom:
    case Shot::Game: break;
    }
    side = std::copysign(std::max(std::fabs(side), MIN_OFFSET), side);   // never where the car drives
    Shot shot;
    shot.type = t;
    shot.zoom = shot_zoom(s_.mix, t);
    shot.shake = t == Shot::Handheld ? 1.0 : 0.0;
    shot.spot_s = spot_s;
    shot.end_s = spot_s + s_.passed * dist * scale;
    shot.pos = path_.point(spot_s) + RacePath::right_of(path_.direction(spot_s)) * side;
    shot.pos.y += up;
    return shot;
}

double ShotPlanner::progress_at(double t) const {
    double prog;
    Vec3 pos;
    return path_.at_time(t, prog, pos) ? prog : path_.length();
}

bool ShotPlanner::make_custom(const CustomShot& c, double prog, double t, Shot& out) {
    double end = progress_at(t + c.secs);
    double spot = c.pass == CustomShot::Never ? end + std::max(NEVER_GAP, (end - prog) * 0.5)
                                              : progress_at(t + c.secs * pass_fraction(c.pass));
    spot = std::min(spot, path_.length());
    if (spot - prog < 1.0) return false;   // the race ends here
    Shape shape = shape_at(spot);
    if ((c.where == CustomShot::Straights && shape == Shape::Bend) ||
        (c.where == CustomShot::Bends && shape != Shape::Bend))
        return false;

    // Side as seen from the camera looking back at the car: its left is
    // the driver's right.
    int side = c.side == CustomShot::Left ? 1 : c.side == CustomShot::Right ? -1
             : std::uniform_int_distribution<int>(0, 1)(rng_) ? 1 : -1;
    // One ticked height range (equal chances), then a height inside it.
    int ranges[HEIGHT_RANGES], n = 0;
    for (int k = 0; k < HEIGHT_RANGES; ++k)
        if (c.heights & (1u << k)) ranges[n++] = k;
    const HeightRange& h = HEIGHTS[n ? ranges[std::uniform_int_distribution<int>(0, n - 1)(rng_)] : 2];
    double up = std::uniform_real_distribution<double>(h.lo, h.hi)(rng_);

    out = Shot{};
    out.type = Shot::Custom;
    out.custom = c.name;
    out.spot_s = spot;
    out.end_s = std::max(end, prog + 1.0);
    out.pos = path_.point(spot) + RacePath::right_of(path_.direction(spot)) * (c.offset * side);
    out.pos.y += up - s_.car_above_road;
    out.zoom = c.zoom;
    out.shake = c.shake;
    return true;
}

bool ShotPlanner::only_game_cams() const {
    const ShotMix& m = s_.mix;
    for (double w : {m.roadside, m.low, m.high, m.long_lens, m.handheld})
        if (w > 0) return false;
    for (const WeightedShot& c : s_.customs)
        if (c.often > 0) return false;
    return true;
}

bool ShotPlanner::make_game(double prog, double t, Shot& out) {
    auto pick = [this](size_t n) { return std::uniform_int_distribution<size_t>(0, n - 1)(rng_); };
    std::vector<const GameCamChoice*> types;
    for (const GameCamChoice& c : s_.game_cams)
        if (!c.views.empty() && (c.name != last_game_ || s_.game_cams.size() == 1)) types.push_back(&c);
    if (types.empty()) return false;
    const GameCamChoice& c = *types[pick(types.size())];
    std::vector<GameCamChoice::View> views;
    for (const auto& v : c.views)
        if (v.cam != last_cam_ || c.views.size() == 1) views.push_back(v);
    const auto& v = views[pick(views.size())];
    double secs = std::uniform_real_distribution<double>(s_.game_secs.min, s_.game_secs.max)(rng_);
    double end = progress_at(t + std::min(secs, game_limit(v)));
    if (end - prog < 1.0) return false;
    out = Shot{};
    out.type = Shot::Game;
    out.custom = c.name;
    out.game_cam = v.cam;
    out.end_s = out.spot_s = end;
    out.pos = path_.point(end);
    last_game_ = c.name, last_cam_ = v.cam;
    return true;
}

double ShotPlanner::game_secs() const {
    double total = 0;
    int types = 0;
    for (const GameCamChoice& c : s_.game_cams) {   // equally likely, and so are the views of each
        if (c.views.empty()) continue;
        double secs = 0;
        for (const auto& v : c.views) secs += average_secs(s_.game_secs, game_limit(v));
        total += secs / double(c.views.size()), ++types;
    }
    return types ? total / types : average_secs(s_.game_secs, s_.game_secs.max);
}

double ShotPlanner::other_secs() const {
    const ShotMix& m = s_.mix;
    auto w = [](double often) { return std::max(often, 0.0); };
    double times = w(m.time_short) + w(m.time_medium) + w(m.time_long);
    double scale = times > 0 ? (w(m.time_short) * s_.short_scale + w(m.time_medium) + w(m.time_long) * s_.long_scale) / times : 1.0;
    double often = w(m.roadside) + w(m.low) + w(m.high) + w(m.long_lens) + w(m.handheld);
    double secs = often * BUILTIN_SECS * m.distance * scale;
    for (const WeightedShot& c : s_.customs) often += w(c.often), secs += w(c.often) * c.shot.secs;
    return often > 0 ? std::max(secs / often, 1.0) : BUILTIN_SECS;
}

bool ShotPlanner::want_game() {
    // No choice between the two kinds: nothing to make up for later either.
    bool possible = s_.game_share > 0 && !s_.game_cams.empty();
    if (!possible || only_game_cams()) return balance_.off(), possible;
    balance_.set_share(s_.game_share);
    return balance_.pick(game_secs(), other_secs(), rng_);
}

double ShotPlanner::side_of(const Shot& shot) const {
    return dot(shot.pos - path_.point(shot.spot_s), RacePath::right_of(path_.direction(shot.spot_s)));
}

Shot ShotPlanner::moved(Shot shot, double spot_s, double side, double up) const {
    shot.end_s += spot_s - shot.spot_s;
    shot.spot_s = spot_s;
    shot.pos = path_.point(spot_s) + RacePath::right_of(path_.direction(spot_s)) * side;
    shot.pos.y += up;
    return shot;
}

bool ShotPlanner::in_view(const Shot& shot, double t) const {
    return view_.watch(shot.pos, shot.spot_s, t, shot.end_s, 0).blocked <= 0;
}

ShotPlanner::Choice ShotPlanner::judge(Shot shot, double t, double max_secs, bool any_clear) const {
    const Watch w = view_.watch(shot.pos, shot.spot_s, t, shot.end_s, max_secs, any_clear ? LEAST_SECS : 0);
    Choice c;
    const double end = w.lost - CUT_BEFORE;   // if it is lost at all
    if (w.lost < 0) {
        c.fit = Fit::Clear;
    } else if (w.blocked <= 0) {   // the car drives out of view a little later: wait for that
        c.fit = Fit::Clear;
        shot.end_s = progress_at(t + end);
    } else {
        const double away = w.pass >= 0 ? std::min(AWAY_SECS, w.secs - w.pass) : 0.0;
        if (w.pass >= 0 && end >= w.pass + away && end >= std::min(LEAST_SECS, w.secs)) c.fit = Fit::Clear;
        else if (end >= LEAST_SECS) c.fit = Fit::NoPass, c.score = end;
        else c.score = -w.blocked / w.secs;
        if (c.fit != Fit::Blocked) shot.end_s = progress_at(t + end);
    }
    c.shot = shot;
    return c;
}

ShotPlanner::Choice ShotPlanner::fit(const Shot& shot, double prog, double t, double max_secs) const {
    Choice best = judge(shot, t, max_secs, false);
    if (best.fit == Fit::Clear) return best;
    const double lead = shot.spot_s - prog, side = side_of(shot), up = shot.pos.y - path_.point(shot.spot_s).y;
    const double least = std::min(NEAREST, lead);
    const bool low = shot.type == Shot::Low;
    for (double higher : low ? std::vector<double>(std::begin(LOW_HIGHER), std::end(LOW_HIGHER))
                             : std::vector<double>(std::begin(HIGHER), std::end(HIGHER))) {
        for (double nearer : NEARER) {
            if (lead * nearer < least) break;
            const double spot = prog + lead * nearer;
            const bool bend = shape_at(spot) == Shape::Bend;
            if (bend && low) continue;
            // First the outside of a bend, or the side planned.
            const double first = bend ? std::copysign(side, -path_.turn(spot)) : side;
            for (double x : {first, -first}) {
                Choice c = judge(moved(shot, spot, x, up + higher), t, max_secs, best.fit != Fit::Blocked);
                if (c.better(best)) best = c;
                if (best.fit == Fit::Clear) return best;
            }
        }
    }
    return best;
}

ShotPlanner::Choice ShotPlanner::fit_custom(const CustomShot& c, const Shot& shot, double t) const {
    const double side = side_of(shot);
    Choice best;
    auto clear = [&](double x, double up) {
        Choice n;
        n.shot = moved(shot, shot.spot_s, x, up);
        const Watch w = view_.watch(n.shot.pos, n.shot.spot_s, t, n.shot.end_s, 0);
        n.fit = w.blocked <= 0 ? Fit::Clear : Fit::Blocked;
        n.score = w.secs > 0 ? -w.blocked / w.secs : 0;
        if (n.better(best)) best = n;
        return best.fit == Fit::Clear;
    };
    std::vector<double> ups{shot.pos.y - path_.point(shot.spot_s).y};
    for (int k = 0; k < HEIGHT_RANGES; ++k)
        if (c.heights & (1u << k))
            for (double part : {0.5, 1.0}) ups.push_back(HEIGHTS[k].lo + (HEIGHTS[k].hi - HEIGHTS[k].lo) * part - s_.car_above_road);
    for (double up : ups)
        if (clear(side, up) || (c.side == CustomShot::Random && clear(-side, up))) break;
    return best;
}

ShotPlanner::Choice ShotPlanner::behind(const Shot& shot, double prog, double t, double max_secs) const {
    const double side = side_of(shot), up = shot.pos.y - path_.point(shot.spot_s).y;
    Choice best;
    for (double past : PAST)
        for (double x : {side, -side}) {
            Shot s = moved(shot, std::max(prog - past, 0.0), x, up);
            s.end_s = progress_at(t + std::min(PAST_SECS, max_secs));
            const Watch w = view_.watch(s.pos, s.spot_s, t, s.end_s, 0);
            const double secs = w.lost >= 0 ? w.lost - CUT_BEFORE : w.secs;
            if (secs < std::min(LEAST_SECS, w.secs)) continue;
            if (w.lost >= 0) s.end_s = progress_at(t + secs);
            Choice c;
            c.shot = s, c.fit = Fit::Behind, c.score = secs;
            if (c.better(best)) best = c;
        }
    return best;
}

Shot ShotPlanner::opening(double prog, double t) {
    double speed = progress_at(t + 1.0) - prog;
    double lead = std::min(std::max(speed * OPEN_SECS, OPEN_MIN), OPEN_MAX);
    Shot shot;   // a roadside shot without the camera type's distance and height factors
    shot.spot_s = std::min(prog + lead, path_.length());
    shot.end_s = shot.spot_s + s_.passed;
    double side = std::max(s_.side, MIN_OFFSET) * outside(shot.spot_s);
    shot.pos = path_.point(shot.spot_s) + RacePath::right_of(path_.direction(shot.spot_s)) * side;
    shot.pos.y += s_.height;
    last_[1] = last_[0], last_[0] = FRoadside;
    Choice c = fit(shot, prog, t, max_secs(1.0));
    if (c.fit != Fit::Clear) {
        Choice b = behind(shot, prog, t, max_secs(1.0));
        if (b.better(c)) c = b;
    }
    // Each pick starts a new planner: without this all would open with the same zoom.
    zooms_.reset(unsigned(std::lround(prog * 100)));
    set_zoom(c.shot);
    return c.shot;
}

void ShotPlanner::set_zoom(Shot& shot) {
    if (!s_.vary_zoom || shot.type == Shot::Custom || shot.type == Shot::Game) return;
    const ZoomKind k = zooms_.next();
    shot.zoom = k == ZoomKind::Medium ? ZOOM_MEDIUM : ZOOM_CHANGE;
    shot.fov = k == ZoomKind::Wide ? WIDE_FOV : 0;
}

Shot ShotPlanner::next(double prog, double speed, double t) {
    Shot shot = choose(prog, speed, t);
    set_zoom(shot);
    return shot;
}

Shot ShotPlanner::choose(double prog, double speed, double t) {
    Shot game;
    if (want_game() && make_game(prog, t, game)) return game;
    Shot::Length len = pick_length();
    double scale = scale_of(len);
    double lead = std::min(std::max(speed * s_.lead_secs, s_.lead_min), s_.lead_max) * s_.mix.distance * scale;
    double spot = std::min(prog + lead, path_.length());
    const double longest = max_secs(s_.mix.distance * scale);
    const double low_at = low_spot(prog, spot - prog);
    Choice lens;
    const bool have_lens = s_.mix.long_lens > 0 && make_long_lens(prog, t, scale, longest, lens);
    Shape shape = shape_at(spot);

    double w[NFAMILY] = {};
    w[FRoadside] = s_.mix.roadside;
    w[FLow] = low_at > 0 ? s_.mix.low : 0.0;
    w[FHigh] = s_.mix.high * (shape == Shape::Bend ? 1.0 : 0.25);
    w[FLong] = have_lens ? s_.mix.long_lens : 0.0;
    w[FHand] = s_.mix.handheld;
    // Custom shot types follow the built-in families (index NFAMILY + k);
    // each candidate is made now, as its spot decides if it suits here.
    const size_t ncust = s_.customs.size();
    std::vector<double> wv(w, w + NFAMILY);
    std::vector<Shot> cust(ncust);
    for (size_t k = 0; k < ncust; ++k) {
        const WeightedShot& c = s_.customs[k];
        wv.push_back(c.often > 0 && make_custom(c.shot, prog, t, cust[k]) ? c.often : 0.0);
    }
    std::vector<double> base = wv;
    for (int f = 0; f < int(wv.size()); ++f) {
        wv[f] = std::max(wv[f], 0.0);
        if (f == last_[0] && f == last_[1]) wv[f] = 0;   // never three in a row...
        else if (f == last_[0]) wv[f] *= REPEAT;
    }
    for (double& x : base) x = std::max(x, 0.0);
    // Until a shot is clear: pick a type, then never that one again.
    Choice best;
    Shot past;   // a roadside or similar shot to start past the camera with
    bool have_past = false;
    for (;;) {
        double total = 0;
        for (double x : wv) total += x;
        if (total <= 0) {   // ...unless nothing else is possible here
            for (double x : base) total += x;
            wv = base;
        }
        if (total <= 0 && best.family >= 0) break;   // all tried
        int f = FRoadside;   // nothing possible at all: a plain roadside shot
        if (total > 0) {
            double r = std::uniform_real_distribution<double>(0, total)(rng_);
            for (f = 0; f < int(wv.size()) - 1 && (r >= wv[f] || wv[f] <= 0); ++f) r -= wv[f];
        }
        wv[f] = base[f] = 0;
        Choice c;
        if (f >= NFAMILY) {
            c = fit_custom(s_.customs[size_t(f - NFAMILY)].shot, cust[size_t(f - NFAMILY)], t);
        } else if (f == FLong) {
            c = lens, c.shot.length = len;
        } else {
            Shot::Type type = f == FLow ? Shot::Low : f == FHigh ? Shot::High
                            : f == FHand ? Shot::Handheld : Shot::Roadside;
            Shot shot = make(type, f == FLow ? low_at : spot, scale);
            shot.length = len;
            if (!have_past || type == Shot::Roadside) past = shot, have_past = true;
            c = fit(shot, prog, t, longest);
        }
        c.family = f;
        if (best.family < 0 || c.better(best)) best = c;
        if (best.fit == Fit::Clear) break;
    }
    if (best.fit != Fit::Clear && have_past) {
        Choice c = behind(past, prog, t, longest);
        c.family = past.type == Shot::Low ? FLow : past.type == Shot::High ? FHigh
                 : past.type == Shot::Handheld ? FHand : FRoadside;
        if (c.better(best)) best = c;
    }
    last_[1] = last_[0], last_[0] = best.family;
    return best.shot;
}
