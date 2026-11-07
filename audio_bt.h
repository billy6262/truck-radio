// =====================================================================================
//  Bluetooth A2DP audio sink -> I2S -> external DAC.
//  Also wires AVRCP metadata + play-status notifications into the shared track state,
//  and exposes transport / volume controls.
// =====================================================================================
#pragma once

#include <Arduino.h>

void audioBtBegin();
void audioBtAdjustVolume(int delta); // +/- AVRCP absolute volume
void audioBtNext();
void audioBtPrev();
void audioBtTogglePlayPause();
void audioBtDisconnect();
uint8_t audioBtGetVolume();
