// =====================================================================================
//  Power management: deep-sleep standby with wake on the volume-knob push.
// =====================================================================================
#pragma once

void powerBegin();  // configure the ACC analog sense pin
bool powerAccOn();  // true while the car's ACC line is powered
void powerUpdate(); // poll ACC; sleeps the radio when ACC turns off (debounced)

void powerEnterStandby();    // disconnect audio, blank display, deep sleep
bool powerWokeFromStandby(); // true if this boot was a wake from standby (ACC or knob)
