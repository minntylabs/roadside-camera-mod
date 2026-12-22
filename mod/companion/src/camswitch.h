// Switches the replay between the mod's marker camera and the game's own
// cameras (README "Game cameras in the shot mix"), and from the opening
// camera a pick shows to the marker camera (slots.h). The game keeps every
// camera of its camera file in one list; the live camera points at the one
// on screen, which decides what its position is relative to and how it is
// aimed. Only those pointers and the live numbers are written.
#pragma once
#include "gamecams.h"
#include "livecam.h"
#include <vector>

class CamSwitch {
public:
    // `cams`: the game's cameras (kept by the caller).
    CamSwitch(const LiveCamera& live, const std::vector<GameCam>& cams) : live_(live), cams_(cams) {}
    // Call when the live camera has just been found showing one of ours:
    // reads where the marker camera and the game's cameras are. False if the
    // game's can't be used (then only the marker camera is ever shown).
    bool bind();
    void forget();
    // False: on the opening camera with no marker camera to go to.
    bool ready() const { return !home_ || marker_; }
    // Has the game put the slot's opening camera on screen (picked, or a cut
    // or restart)? `p`: the live position.
    bool at_opening(const Vec3& p) const;
    // Does the game show that opening camera now, whatever the live position?
    // (Just after a pick that is still the last camera's.)
    bool on_opening() const;
    // Where the game's list has the slot's own cameras: the marker camera, and
    // the opening camera if there is one.
    std::vector<uint64_t> own_elements() const;
    // The car's size, or nullptr: not known, then cameras that need it can't be shown.
    void set_box(const CarBox* box) { have_box_ = box, box_ = box ? *box : CarBox(); }
    bool can_show(int cam) const {
        return cam >= 0 && size_t(cam) < element_.size() && element_[cam] && (have_box_ || !cams_[cam].by_size);
    }
    // The game's cameras found, of replay camera type `slot` (indices into cams).
    const std::vector<int>& usable(int slot) const { return usable_[slot]; }

    // Puts game camera `cam` on screen, `t` seconds into its movement (if can_show()).
    void show(int cam, double t);
    // Moves the game camera on screen (moving ones only).
    void move(double t) const;
    // Back to the marker camera, aimed straight at the car.
    void show_marker();
    // Is a game camera on screen because of show()?
    bool showing_game() const { return cam_ >= 0; }
    // ...and is it still, or did the player choose another camera?
    bool still_showing() const;

private:
    void point_at(uint64_t element) const;
    void pose(const CamPose& p) const;
    const LiveCamera& live_;
    const std::vector<GameCam>& cams_;
    std::vector<uint64_t> element_;   // each camera's place in the game's list (0: not there)
    std::vector<int> usable_[SLOT_COUNT];
    uint64_t marker_ = 0;             // the marker camera's place
    uint64_t home_ = 0;               // the opening camera's; 0: older install, the menu shows the marker
    int32_t chosen_ = 0;              // the player's choice (list index) while ours was picked
    int cam_ = -1;                    // game camera on screen, -1: the marker
    GameCam shown_;                   // that camera, fitted to the car
    CarBox box_;
    bool have_box_ = false;
};
