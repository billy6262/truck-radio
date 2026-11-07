// =====================================================================================
//  Global UI mode, owned by the display board. Reported to the core over the link
//  (MSG_MODE) so the core knows whether the knobs drive audio or the set-time screen.
//  Values intentionally match LINK_MODE_* in link_protocol.h.
// =====================================================================================
#pragma once

enum AppMode
{
    MODE_CLOCK = 0,   // normal face: clock + track info
    MODE_SET_TIME = 1 // touch/encoder time-setting screen
};

extern volatile AppMode g_mode;
