// =====================================================================================
//  Clock time keeping.
//  Time is held in the ESP32 system clock (libc gettimeofday), which keeps running
//  through deep sleep. A magic flag in RTC-retained memory tells us whether the user
//  has ever set the time; it survives deep-sleep wake but is cleared on a cold boot
//  (full power loss), at which point the UI prompts for a manual set.
// =====================================================================================
#pragma once

void clockBegin();
bool clockIsValid();
void clockSet(int hour, int minute);
void clockGetHM(int &hour, int &minute);
