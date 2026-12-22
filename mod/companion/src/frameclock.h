// When to write the zoom, and for what moment. The game reads its clock
// and, about 1.5 ms later, places the camera for that frame. A zoom written
// around then hits one frame or the next by chance, so near the car (where
// it changes most) it stood still for a frame and then jumped two steps. So
// each frame's zoom is written halfway through the frame before.
// The clock also skips or repeats a frame about twice a second while the car
// moves on evenly: such steps are smoothed out.
#pragma once

class FrameClock {
public:
    // Start afresh (new camera).
    void reset() { started_ = false; }
    // The clock as read now; `now`: wall clock (s, finer than 1 ms). Call
    // about once a ms. True when it is time to write; at() is then the clock
    // to write for.
    bool step(double now, double clock);
    double at() const { return at_; }

private:
    void start(double now, double clock);
    bool started_ = false, pending_ = false;
    double at_ = 0;            // clock to write for
    double est_ = 0;           // smoothed clock at the last frame
    double clock_ = 0, seen_ = 0;   // last clock value, and when it came
    double step_ = 1.0 / 60;   // clock per frame (negative during a rewind)
    double frame_ = 1.0 / 60;  // wall time per frame
    int odd_ = 0;              // unusual frames in a row
};
