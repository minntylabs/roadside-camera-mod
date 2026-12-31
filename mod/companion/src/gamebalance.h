// Keeps the game's own cameras at their share of the shots in a replay,
// however long any of the shots are.
//
// It counts how many game camera shots the viewer is still owed (negative:
// has had too many). Each choice stays random; what is owed only makes one
// kind more or less likely, so there are no long runs of one kind and no
// fixed pattern.
#pragma once
#include <random>

class GameBalance {
public:
    // The share of the shots wanted (0-1). A new share starts the count again.
    void set_share(double share);
    // Should the next shot be a game camera?
    bool pick(std::mt19937& rng) const;
    // The shot chosen in the end, once for each.
    void chosen(bool game);
    void reset() { owed_ = 0; }
    // No choice between the two kinds for now: count nothing.
    void off() { set_share(0); }
    double owed() const { return owed_; }   // game camera shots

private:
    double share_ = 0, owed_ = 0;
};
