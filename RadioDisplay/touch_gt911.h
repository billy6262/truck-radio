// =====================================================================================
//  GT911 capacitive touch (single point) on the shared I2C bus. Reset is on the TCA9554
//  expander (TP_RST = EXIO2); the controller is polled, the INT line is not required.
// =====================================================================================
#pragma once

#include <Arduino.h>

bool touchBegin();                    // reset + probe (0x5D / 0x14); false if not found
bool touchGet(int32_t &x, int32_t &y); // true while a finger is down; x/y in screen pixels
void touchSleep();                    // hold the controller in reset for standby
