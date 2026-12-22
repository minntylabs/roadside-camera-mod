// Keeps the game's own cameras at their share of the viewing time during a
// replay, whatever the lengths of the shots around them.
//
// It counts how many seconds of game cameras the viewer is still owed
// (negative: has had too many). Each choice stays random; what is owed only
// makes one kind more or less likely, so there is no fixed pattern.
#pragma once
#include <random>

class GameBalance {
public:
    // The share wanted (0-1). A new share starts the count again.
    void set_share(double share);
    // A shot was on screen for another `secs` s.
    void shown(bool game, double secs);
    // Should the next shot be a game camera? The usual lengths (s) of game
    // camera shots and of the others turn the share of time into a chance.
    bool pick(double game_secs, double other_secs, std::mt19937& rng);
    void reset() { owed_ = 0; }
    // No choice between the two kinds for now: count nothing.
    void off() { set_share(0); }
    double owed() const { return owed_; }   // s of game cameras

private:
    double share_ = 0, owed_ = 0;
};
