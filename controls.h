// =====================================================================================
//  Rotary encoders + push buttons.
//    VOL encoder : rotate -> volume; press -> standby.
//    TRACK encoder: rotate -> next/prev; short press -> play/pause; long press -> set time.
//  Behaviour is mode-aware: in the set-time screen the encoders adjust hours/minutes.
// =====================================================================================
#pragma once

void controlsBegin();
void controlsUpdate(); // call frequently from loop()
