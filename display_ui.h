// =====================================================================================
//  Display UI: vintage Ford F100 round clock face, centre track readout, volume/play
//  overlays, and a touch/encoder time-setting screen. Rendered with LovyanGFX.
// =====================================================================================
#pragma once

#include <stdint.h>

class LGFX; // defined in LGFX_Config.h

void uiBegin(LGFX *gfx);
void uiTick(); // call frequently from loop()

void uiSetBacklight(bool on);
void uiForceRedraw();
void uiPrepareForSleep(); // blank + sleep the panel and latch the backlight off for deep sleep

void uiNotifyVolume(uint8_t volume); // flash a volume overlay

// --- time-setting screen (driven by controls) ---
void uiEnterSetTime();
void uiSetTimeAdjustHour(int delta);
void uiSetTimeAdjustMinute(int delta);
void uiSetTimeConfirm();
void uiSetTimeCancel();
