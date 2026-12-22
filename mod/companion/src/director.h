// The companion's main loop as a small state machine, so the player can
// use the replay freely: restart it, let it end, switch to other camera
// types and back. States:
//   FindCamera - none of the mod's cameras showing; keep looking for one,
//                and watch the live camera all the time once its
//                place is known (camwatch.h), so a pick is seen at once
//                (read-only, nothing is written). The camera found
//                tells which slot plays, so which camera type to use.
//                Until the first shot the game shows the slot's opening
//                camera, fixed to the car (slots.h).
//   Run        - move the camera: the replay clock gives the race time,
//                the newest race line gives the car's place at that time.
//                Falls back to FindCamera when the live camera is no
//                longer ours for HOLD_SECS (another type was chosen; one
//                failed read is not enough), and carries on if the camera
//                turns up again at the spot we left it. It also looks
//                for a new camera object: a Restart with loading can make
//                one while the old one stays readable.
// Where the live cameras are comes from a fixed trail (camtrail.h). Memory is
// searched only if that fails; when, is decided in one place for both states
// (searchpace.h). Searches run in the background (camsearch.h): no step ever
// waits for one. The trail is only followed while a replay of the latest race
// can be showing, like the searches: the camera it leads to is also there, with
// the last thing it showed, in menus and while driving.
#pragma once
#include "camswitch.h"
#include "camwatch.h"
#include "carsize.h"
#include "frameclock.h"
#include "gameclock.h"
#include "racepath.h"
#include "roadside.h"
#include "say.h"
#include "searchpace.h"
#include "settings.h"
#include "shake.h"
#include "slots.h"
#include <functional>
#include <memory>
#include <string>

class Director {
public:
    // The newest saved race line, null if none; asked for at every step.
    using Newest = std::function<std::shared_ptr<const RacePath>()>;
    // `cams`: the game's own cameras (gamecams.h; kept by the caller).
    // `set` may change between steps (the camera type's numbers are
    // picked up at the next step). `say`: messages to the player; `detail`:
    // more, for the log file, also from the threads that search.
    Director(const GameProcess& g, const Settings& set, const std::vector<GameCam>& cams, Newest newest, Say say,
             Say detail = {});
    // The newest Data Out values; call before each step.
    void telemetry(bool racing, bool in_event) {
        pace_.telemetry(racing, in_event);
        if (racing) size_.driving();
    }
    // One step; call in a loop. Returns how long to sleep (ms).
    int step(double now);
    // One line on where the car is thought to be (empty unless running).
    std::string debug() const;
    // Is a search for a camera running? (tests)
    bool searching() { return watch_.searching(); }

private:
    enum class State { FindCamera, Run };
    enum class Follow { Unknown, Yes, NotThisRace, NoLine, OldLine, NoMarker };
    int find_camera(double now);
    void read_clock(double now);             // tells pace_ whether the latest race's replay can be showing
    int run(double now);
    void lose_camera(const char* why);       // back to FindCamera
    bool reclaim_camera();                   // the camera we lost is still at our spot
    std::string camera_problem(Vec3& p) const;   // why the camera is not ours; empty: it is
    void start_run();
    bool look_for_new_camera(double now);
    void use_newest_line();
    void use_camera(uint64_t addr, int slot);   // sets slot_, binds switch_
    std::string slot_text() const;              // slot_ and its camera type, for the log
    // Follows the trail if a replay can be showing. True: it works, no search needed.
    bool follow_trail(double now) { return pace_.allowed() && watch_.follow_trail(now); }
    void search(double now, CameraSearch::Kind kind);
    bool cameras_loading(double now);   // the game's camera list isn't complete yet, just after a pick
    void tell_shot();            // details of a new shot
    void announce(Follow f);

    // Reads the car's size while the game shows the opening camera. True:
    // don't move the camera yet.
    bool measure_car(double now, const Vec3& p);
    void update_style();         // active_ = settings + the slot's camera type
    void update_shake();         // shake on during handheld shots only

    const Settings& set_;
    const std::vector<GameCam>& game_cams_;
    Style active_;               // what lf_ uses (declared before it)
    LiveCamera cam_;
    CameraWatch watch_;          // where the live camera is, whatever it shows
    CamSwitch switch_;           // puts the game's cameras on screen
    CarSize size_;               // the car's size, for the game cameras that need it
    bool cams_missing_ = false;  // told the player they can't be used
    Shake shake_;
    bool shake_missing_ = false; // told the player handheld needs a new install
    GameClock clock_;
    FrameClock frames_;          // when to move the camera, and for what clock
    Roadside lf_;
    Say say_, detail_;
    Seldom tell_shot_{0.5}, tell_reset_{1.0}, tell_no_search_{10.0};
    int told_jump_ = 0;          // the shot last told
    Newest newest_;
    std::shared_ptr<const RacePath> latest_;   // the newest race line
    std::shared_ptr<const RacePath> line_;     // the one the shots use; stays while they need it
    bool have_time_ = false;     // the replay clock could be read in this step...
    float time_ = 0;             // ...and says this
    Follow follow_ = Follow::Unknown;   // last announced
    State state_ = State::FindCamera;
    int slot_ = 0;               // replay camera slot showing (slots.h)
    bool located_ = false;       // said that the live camera is known before a pick
    bool hinted_ = false;        // told the player what to do
    double run_since_ = -1;      // when its camera list was first seen to be incomplete (-1: not so far)
    double problem_since_ = 0;   // Run: camera not ours since this time (0: it is)
    SearchPace pace_;            // when to search
    double next_look_ = 0;       // Run: next look at the trail and the cameras known, for a pick
    float last_clock_ = 0;       // (for --debug)
    double race_time_ = 0;       // last race time (for --debug)
};
