// =====================================================================================
//  Core side of the UART link to the RadioDisplay board.
//
//  Outbound: pushes track/playback state, volume-overlay events, forwarded knob events
//            and the SLEEP command.
//  Inbound : the display's UI mode (so knobs can be routed to the set-time screen) and
//            touch commands (play/pause, next, prev).
//
//  All link I/O happens on the Arduino loop task, so no locking is needed here.
// =====================================================================================
#pragma once

#include <Arduino.h>

// wakeDisplay: true  -> send the wake pulse so a sleeping display boots.
//              false -> stay quiet (ACC boot gate going straight back to sleep), so a
//                       sleeping display isn't woken for nothing.
void displayLinkBegin(bool wakeDisplay);
void displayLinkUpdate(); // call every loop(): RX handling + periodic state push

uint8_t displayLinkUiMode(); // LINK_MODE_* (falls back to CLOCK if the display goes silent)

void displayLinkSendVolume(uint8_t volume);                         // flash the volume overlay
void displayLinkSendInput(uint8_t src, uint8_t kind, int8_t delta); // forward a knob event

// Prepare the link for deep sleep. If notifyDisplay, send SLEEP and wait briefly for the
// display's ACK. Either way, latch TX HIGH so the line stays idle through deep sleep
// (a LOW on that line is what wakes the display). Call right before deep sleep.
void displayLinkSleep(bool notifyDisplay);
