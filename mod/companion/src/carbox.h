// The car's size as the game sees it, and how the game fits a camera to it
// (measured on three cars, exact; README "Game cameras in the shot mix").
// A BoundingBoxSpace position in the camera file is not in metres: per
// axis, -1..1 spans the car's box, and outside that the distance from the box
// is kept. The game does this only when it picks a camera itself, so the mod
// has to do it for the cameras it puts on screen.
#pragma once
#include "vec.h"

// Metres from the car's origin: x sideways, y up, z forward.
struct CarBox {
    double half_width = 0, bottom = 0, top = 0, rear = 0, front = 0;
};

// The live position of a camera with file position `key` on a car of this size.
Vec3 fit_position(const Vec3& key, const CarBox& box);

// The other way round: the car's size from the live position `p` of an opening
// camera (slots.h) with file position `key`. That camera stands ahead, above
// and to the side, so width, top and front are exact; rear and bottom are
// estimated from them. False if no car has that size: `p` is not (yet) the
// opening camera's.
bool box_from_opening(const Vec3& p, const Vec3& key, CarBox& box);

// The same car size, within measuring noise?
bool same_box(const CarBox& a, const CarBox& b);
