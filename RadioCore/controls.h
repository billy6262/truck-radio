// =====================================================================================
//  Rotary encoders + push buttons (wired to the core board).
//    VOL encoder  : rotate -> volume; press -> standby.
//    TRACK encoder: rotate -> next/prev; short press -> play/pause; long press -> set time.
//  Mode-aware: while the display shows the set-time screen, every knob event is forwarded
//  to it over the link (track = hour, volume = minute, track press = save, vol press = cancel).
// =====================================================================================
#pragma once

void controlsBegin();
void controlsUpdate(); // call frequently from loop()
