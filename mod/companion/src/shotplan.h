// Shot planner: when a shot ends, picks the next one from the shape of
// the race line ahead (the whole line is known in a replay):
//   Roadside - beside the road at head height (outside of bends);
//   Low      - just above the road, at its edge; straights and gentle bends;
//   High     - 10-20 m up beside a bend, showing the corner's shape;
//   LongLens - far down a long straight, zoomed right in;
//   Handheld - a Roadside spot with the game's camera-operator shake on
//              (shake.h);
//   Custom   - one of the player's own shot types (shottype.h): placed so
//              the car passes the camera at the chosen point of the shot
//              time, from the car's real progress along the race line.
//   Game     - one of the game's own cameras (for a time in Style::game_secs).
// First GameBalance (gamebalance.h) decides between a game camera and the
// rest, by their share of the viewing time so far. Game cameras are all equally likely, but not the same one
// twice running. The rest are weighted by the settings and avoid repeating
// the same type (never three in a row, not counting game cameras between). Each built-in shot is also short,
// medium or long (weighted too): it starts and ends nearer to / further
// from the camera. No camera stands nearer than MIN_OFFSET to the
// line the car drove.
// A shot must show the car from the cut to the end (roadview.h). It ends
// just before the car drives out of view behind a bend or rise. If the
// spot is no good, others are tried: the other side of the road, nearer,
// higher (not Low), then other shot types; then a shot that ends before
// the car reaches the camera, one that starts with the car already past
// it, and last the spot that hides the car least. Custom shots keep what
// the player chose: only the side and height vary, among those ticked.
// Obstacles (hedges, walls) are not known.
#pragma once
#include "gamebalance.h"
#include "racepath.h"
#include "roadview.h"
#include "style.h"
#include "zoommix.h"
#include <random>
#include <string>

const char* shot_name(int type);   // Shot::Type

struct Shot {
    enum Type { Roadside, Low, High, LongLens, Handheld, Custom, Game };
    static constexpr int TYPE_COUNT = 7;
    Type type = Roadside;
    std::string custom;  // Custom, Game: the shot type's / replay camera type's name
    int game_cam = -1;   // Game: which camera (gamecams.h index)
    double spot_s = 0;   // progress along the line the camera stands at
    double end_s = 0;    // the shot ends when the car's progress passes this
    Vec3 pos{};          // camera position
    double zoom = ZOOM_CHANGE;   // camtype.h ZOOM_*
    double fov = 0;      // wide angle: this field of view all through (degrees); 0: `zoom` says
    double shake = 0;    // handheld shake strength (0 = none, 1 = normal)
    enum Length { Short, Medium, Long };
    Length length = Medium;   // built-in shots only
    std::string name() const { return type == Custom || type == Game ? custom : shot_name(type); }
};
// The zoom setting (camtype.h ZOOM_*) a camera type gives shot type `t`.
double shot_zoom(const ShotMix& m, Shot::Type t);
const char* length_name(Shot::Length l);

class ShotPlanner {
public:
    ShotPlanner(const RacePath& p, const Style& s) : path_(p), s_(s), view_(p, s) {}
    // Is the car in view all through `shot` (as planned, starting at race time `t`)?
    bool in_view(const Shot& shot, double t) const;
    // The next shot for a car at progress `prog` driving at `speed` (m/s)
    // at race time `t` (s).
    Shot next(double prog, double speed, double t);
    // The shot shown at once when the player picks the camera type, even
    // while paused: a plain roadside shot from close by, whatever the mix
    // says, so the car is large and hardly ever hidden.
    Shot opening(double prog, double t);
    // Shot `shot` was on screen for another `secs` s.
    void shown(const Shot& shot, double secs) { balance_.shown(shot.type == Shot::Game, secs); }
    // Forget the recent shots (replay restarted).
    void reset() { balance_.reset(), zooms_.reset(1), last_[0] = last_[1] = -1, last_game_.clear(), last_cam_ = -1; }

    // Furthest camera progress in [prog + long_min, prog + long_max] from
    // which the line back to `prog` stays in view (within long_bend of the
    // straight line of sight, no rise between that hides it); 0 if none
    // (no long straight ahead).
    double straight_end(double prog) const;
    const GameBalance& balance() const { return balance_; }

private:
    enum class Shape { Straight, Gentle, Bend };
    Shape shape_at(double s) const;
    // The next shot without the zoom a built-in camera type gives it.
    Shot choose(double prog, double speed, double t);
    void set_zoom(Shot& shot);   // that zoom, once the camera's place is final
    Shot make(Shot::Type t, double spot_s, double scale);
    // A custom shot starting now; false if it doesn't suit the track here.
    bool make_custom(const CustomShot& c, double prog, double t, Shot& out);
    // A game camera shot starting now; false if there is none to show or
    // the race ends here.
    bool make_game(double prog, double t, Shot& out);
    // How well a shot shows the car; better ones first.
    enum class Fit { Clear, NoPass, Behind, Blocked };
    struct Choice {
        Shot shot;
        Fit fit = Fit::Blocked;
        double score = -1;     // among the same fit: more is better
        int family = -1;
        bool better(const Choice& o) const { return fit != o.fit ? fit < o.fit : score > o.score; }
    };
    // Judges `shot` starting at `t` and sets its end to where the car is lost.
    // `any_clear`: a spot that is clear for part of the shot is known, so
    // one that hides the car sooner needs no closer look.
    Choice judge(Shot shot, double t, double max_secs, bool any_clear) const;
    // `shot`, or the first spot like it that is clear, or the best there is.
    Choice fit(const Shot& shot, double prog, double t, double max_secs) const;
    Choice fit_custom(const CustomShot& c, const Shot& shot, double t) const;
    // The furthest long-lens shot starting now that is clear; false if there is none.
    bool make_long_lens(double prog, double t, double scale, double max_secs, Choice& out);
    // The furthest place for a low shot, at most `lead` m ahead and not in a bend; 0 if none.
    double low_spot(double prog, double lead) const;
    // The best shot of the kind of `shot` with the car already past the camera.
    Choice behind(const Shot& shot, double prog, double t, double max_secs) const;
    // `shot` with the camera moved: beside the line at `spot_s`, `side` m to the right, `up` m above it.
    Shot moved(Shot shot, double spot_s, double side, double up) const;
    double side_of(const Shot& shot) const;   // m to the right of the line
    double max_secs(double scale) const { return s_.shot_max * scale; }
    bool only_game_cams() const;   // nothing else is ever used by this camera type
    bool want_game();              // should the next shot be a game camera?
    double game_secs() const;      // how long this camera type's game camera shots last on average (s)
    double other_secs() const;     // about how long this camera type's other shots last (s)
    double progress_at(double t) const;   // car's progress at race time t (line end after it)
    Shot::Length pick_length();
    double scale_of(Shot::Length l) const;
    int outside(double s);         // side (+1 right, -1 left) away from the bend
    const RacePath& path_;
    const Style& s_;
    RoadView view_;
    std::mt19937 rng_{20261220};
    GameBalance balance_;
    ZoomMix zooms_;
    int last_[2] = {-1, -1};       // the two previous shot types (built-in family or custom index), game cameras left out
    std::string last_game_;        // the last game camera type shown...
    int last_cam_ = -1;            // ...and which of its views
    int alt_side_ = 1;
};
