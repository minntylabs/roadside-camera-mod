// Tells when the camera thread was held up, which shows as a jerky shot: a
// step that took long, or a wait between two steps that lasted much longer
// than asked. Both take well under 5 ms otherwise. One line at once, then the
// ones after it summed up.
#pragma once
#include "say.h"

class SlowSteps {
public:
    static constexpr double LIMIT = 0.020;     // s; more than a frame at 60 per second
    static constexpr double SUM_UP = 10;       // s between two lines

    explicit SlowSteps(Say detail) : detail_(std::move(detail)) {}
    // After every step. `took`: its time; `late`: how much too long the wait
    // before it was (s).
    void step(double now, double took, double late);

private:
    const Say detail_;
    double next_ = 0;            // no line before this time
    int more_ = 0;               // slow ones since the last line...
    double longest_ = 0;         // ...and the longest of them
};
