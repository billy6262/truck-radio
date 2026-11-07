// =====================================================================================
//  On-board I/O for the Waveshare ESP32-S3-Touch-LCD-2.8C:
//    - the shared I2C bus (GT911 touch, PCF85063 RTC, TCA9554 expander), via Arduino Wire
//    - the TCA9554 I/O expander, which carries LCD reset, LCD SPI chip-select, touch reset,
//      TF-card CS and the buzzer
//  Everything here runs on the Arduino loop task only (no locking).
// =====================================================================================
#pragma once

#include <Arduino.h>

bool boardIoBegin(); // start I2C, drive the expander to safe defaults; false if no expander

void exioWrite(uint8_t bit, bool level); // set one expander output (EXIO_* in config.h)

bool i2cProbe(uint8_t addr);
bool i2cWriteReg8(uint8_t addr, uint8_t reg, const uint8_t *data, size_t len);
bool i2cReadReg8(uint8_t addr, uint8_t reg, uint8_t *data, size_t len);
