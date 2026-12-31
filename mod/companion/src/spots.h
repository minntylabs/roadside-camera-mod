// When to cut to the next shot: the car's progress along the race line
// comes from the replay clock (RacePath::at_time); a shot lasts until
// the end the shot planner gave it: the car well past the camera, still in
// view (or the replay jumps away from it), then the shot planner (shotplan.h) picks the next one.
// The first shot starts at once, paused or not.
// When the replay is restarted, the planner forgets the shots so far.
#pragma once
#include "shotplan.h"
#include <deque>
#include <utility>

class PathSpots {
public:
    PathSpots(const RacePath& p, const Style& s) : path_(p), planner_(p, s) {}
    // New shot when it is time to cut, else false. `progress`: the car's
    // progress along the line (m) at race time `t`; `now`: wall clock (s).
    bool update(double now, double t, double progress, Shot& shot);
    // Start over (no shot yet).
    void reset() { have_ = timing_ = false, hist_.clear(), planner_.reset(); }
    const RacePath& path() const { return path_; }
    const ShotPlanner& planner() const { return planner_; }

private:
    void start(const Shot& next, double progress, Shot& shot);
    void notice_restart(double t, double progress);
    const RacePath& path_;
    ShotPlanner planner_;
    Shot shot_;
    double start_prog_ = 0;   // car's progress when the shot began
    bool have_ = false;
    bool timing_ = false;     // last_t_ is set:
    double last_t_ = 0;       // race time at the last update
    std::deque<std::pair<double, double>> hist_;   // (time, progress)
};
