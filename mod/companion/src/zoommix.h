// How the built-in camera types zoom their roadside shots. A zoom that always
// follows the car makes it look slow, so many shots keep one zoom from start
// to end: a wide angle, in which the car rushes past, or a medium one.
// Only the zoom is chosen here, never where the camera stands or for how long.
#pragma once
#include <random>

enum class ZoomKind { Follow, Medium, Wide };   // Follow: the car stays the same size
constexpr int ZOOM_KINDS = 3;

constexpr double ZOOM_SHARE[ZOOM_KINDS] = {0.35, 0.25, 0.40};   // of the shots
constexpr double WIDE_FOV = 55.0;   // degrees: the wide angle

class ZoomMix {
public:
    // Forget the shots so far. `seed`: where the choices start.
    void reset(unsigned seed) { rng_.seed(seed), shots_ = 0, used_[0] = used_[1] = used_[2] = 0; }
    // The zoom of the next shot; the shares hold over the shots so far.
    ZoomKind next();

private:
    std::mt19937 rng_{1};
    int shots_ = 0, used_[ZOOM_KINDS] = {};
};
