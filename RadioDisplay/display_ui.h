// =====================================================================================
//  Display UI: vintage Ford F100 round clock face on the 480x480 round panel, centre
//  track readout, play/pause glyph, volume gauge on the bezel, and a touch/encoder
//  time-setting screen. Rendered with LovyanGFX.
// =====================================================================================
#pragma once

#include <stdint.h>

class LGFX; // defined in LGFX_Config.h

void uiBegin(LGFX *gfx);
void uiTick(); // call frequently from loop()

void uiForceRedraw();
void uiPrepareForSleep(); // blank + sleep the panel and latch the backlight off for deep sleep

void uiNotifyVolume(uint8_t volume);                       // flash the volume gauge (from the core)
void uiHandleInput(uint8_t src, uint8_t kind, int8_t delta); // knob event forwarded by the core

void uiDebugPoll(); // serial debug keys (screenshot / demo state), see UI_DEBUG_COMMANDS

// --- time-setting screen ---
void uiEnterSetTime();
void uiSetTimeAdjustHour(int delta);
void uiSetTimeAdjustMinute(int delta);
void uiSetTimeConfirm();
void uiSetTimeCancel();
