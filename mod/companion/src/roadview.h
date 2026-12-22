// Can a camera beside the road see the car? Judged from the race line
// alone: the road is known where the car drove, nothing else is.
//   Rise - blocked where the line of sight passes under the road or too
//          close above it (Style::view_rise);
//   Bend - blocked where the line of sight leaves the road by more than
//          Style::view_bend: walls, trees and banks stand inside bends.
//          High cameras may look across, but only where the line of sight
//          is at least view_over above the road (it gets low near the car).
// It must be right for the whole shot, not just most of it: when the view
// is blocked the game itself moves the camera up to the car for that time,
// and the zoom, meant for the far spot, then shows only a bit of the car.
#pragma once
#include "racepath.h"
#include "style.h"

// How the car is seen from a camera place during a shot (times in s after
// the shot begins; -1: does not happen).
struct Watch {
    double secs = 0;      // the shot as planned lasts this long...
    double blocked = 0;   // ...and the car is hidden for this much of it
    double lost = -1;     // the car is hidden for the first time (may be after the planned end)
    double pass = -1;     // the car passes the camera
};

class RoadView {
public:
    RoadView(const RacePath& p, const Style& s) : path_(p), s_(s) {}
    // Is the car at progress `car_s`, position `car`, in clear view of a
    // camera at `cam`, which stands beside the line at progress `spot_s`?
    bool clear(Vec3 cam, double spot_s, double car_s, Vec3 car) const;
    // Follows the car's real drive from race time `t` until its progress
    // passes `end_s`, and on (a moment longer at least)
    // until the view is lost or `max_secs` are over. Stops at once if the
    // view is lost within `give_up` s.
    Watch watch(Vec3 cam, double spot_s, double t, double end_s, double max_secs, double give_up = 0) const;

private:
    const RacePath& path_;
    const Style& s_;
};
