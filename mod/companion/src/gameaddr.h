// Fixed places in the game's program (forzahorizon6.exe), all relative to where
// it is loaded (GameProcess::base()). Found for one version of the game: an
// update will probably move them. Then the clock and the camera trail must be
// found again; the log says so (camtrail.h).
#pragma once
#include <cstdint>

namespace gameaddr {
// The game's running clock (gameclock.h): [CLOCK_ROOT] + CLOCK.
const uint64_t CLOCK_ROOT = 0xa88e520, CLOCK = 0x338;

// The live replay cameras (camtrail.h): [[CAMERA_ROOT] + REPLAY_CAMERA] + LIVE_POSITION.
const uint64_t CAMERA_ROOT = 0xa8fe160;         // pointer: the game's camera object, which owns the others
const uint64_t CAMERA_ROOT_CLASS = 0x6513620;   // what its first value points to: its class
const uint64_t REPLAY_CAMERA = 0x880;           // pointer in it: the replay camera
const uint64_t REPLAY_CAMERA_2 = 0x870;         // another of the same class, never seen in use
const uint64_t REPLAY_CAMERA_CLASS = 0x6513ac0; // "Camera::CTSCCamera" in the game
const uint64_t LIVE_POSITION = 0xaa8;           // in a replay camera: the live position (livecam.h)
}  // namespace gameaddr
