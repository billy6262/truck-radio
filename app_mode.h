// =====================================================================================
//  Global UI mode shared between the controls and the display.
// =====================================================================================
#pragma once

enum AppMode
{
    MODE_CLOCK,   // normal face: clock + track info
    MODE_SET_TIME // touch/encoder time-setting screen
};

extern volatile AppMode g_mode;
