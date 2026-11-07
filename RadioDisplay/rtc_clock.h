// =====================================================================================
//  Clock time keeping on the display board's PCF85063 RTC.
//
//  The RTC keeps counting while the S3 deep-sleeps (the board stays on constant power),
//  and -- if a cell is fitted to the board's RTC-battery header -- through a full power
//  loss too. Its oscillator-stop (OS) flag tells us whether the time can be trusted; if
//  not, the UI prompts for a manual set.
//
//  If the RTC doesn't answer on I2C, this falls back to the ESP32 system clock plus a
//  deep-sleep-retained "was set" flag (the old single-board behaviour).
// =====================================================================================
#pragma once

void clockBegin();
void clockUpdate(); // call from loop(); re-reads the RTC twice a second
bool clockIsValid();
void clockSet(int hour, int minute);
void clockGetHM(int &hour, int &minute);
