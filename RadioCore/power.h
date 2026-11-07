// =====================================================================================
//  Power management: ACC sense + deep-sleep standby. The core board is the sleep/wake
//  master: it tells the display board to standby over the link before sleeping itself,
//  and wakes it again with a pulse on the link TX line after it boots.
// =====================================================================================
#pragma once

void powerBegin();  // configure the ACC analog sense pin
bool powerAccOn();  // true while the car's ACC line is powered
void powerUpdate(); // poll ACC; sleeps the radio when ACC turns off (debounced)

// Disconnect audio, put the display to sleep (if notifyDisplay), deep sleep. Does not return.
// notifyDisplay=false is only for the boot gate after a wake from standby, when the display
// is known to be asleep already and sending to it would wake it.
void powerEnterStandby(bool notifyDisplay);
bool powerWokeFromStandby(); // true if this boot was a wake from standby (ACC or knob)
