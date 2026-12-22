// Everything the player can set: roadside.ini (style.h: switches and
// detailed distances) and cameras.ini (slotconfig.h: slots and camera
// types). The window edits a copy and hands it to the camera thread.
#pragma once
#include "slotconfig.h"
#include "style.h"

struct Settings {
    Style style;
    SlotConfig cams;
};
