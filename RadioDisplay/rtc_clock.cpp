// =====================================================================================
//  Clock time keeping implementation (PCF85063 + system-clock fallback).
// =====================================================================================
#include "rtc_clock.h"
#include "config.h"
#include "board_io.h"

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>

// PCF85063 registers
static constexpr uint8_t PCF_REG_CTRL1 = 0x00;   // bit5 STOP, bit1 12_24 (0 = 24 h)
static constexpr uint8_t PCF_REG_SECONDS = 0x04; // bit7 OS = oscillator stopped -> time invalid
static constexpr uint8_t PCF_CTRL1_STOP = 0x20;
static constexpr uint8_t PCF_CTRL1_12H = 0x02;
static constexpr uint8_t PCF_SEC_OS = 0x80;

static bool s_rtcOk = false;
static bool s_valid = false;
static int s_hour = 12;
static int s_min = 0;
static uint32_t s_lastRead = 0;

// Fallback only (no RTC): system clock survives deep sleep, this flag survives with it.
static const uint32_t VALID_MAGIC = 0xC10CC0DEu;
RTC_DATA_ATTR static uint32_t s_sysMagic = 0;

static uint8_t bcd2bin(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static void readNow()
{
    if (s_rtcOk)
    {
        uint8_t r[3];
        if (i2cReadReg8(I2C_ADDR_PCF85063, PCF_REG_SECONDS, r, sizeof(r)))
        {
            s_valid = !(r[0] & PCF_SEC_OS);
            s_min = bcd2bin(r[1] & 0x7F);
            s_hour = bcd2bin(r[2] & 0x3F);
        }
        return;
    }

    s_valid = (s_sysMagic == VALID_MAGIC);
    time_t now = time(nullptr);
    struct tm local;
    localtime_r(&now, &local);
    s_hour = local.tm_hour;
    s_min = local.tm_min;
}

void clockBegin()
{
    s_rtcOk = i2cProbe(I2C_ADDR_PCF85063);
    if (s_rtcOk)
    {
        // Make sure the oscillator runs and the hours register is 24 h.
        uint8_t c1;
        if (i2cReadReg8(I2C_ADDR_PCF85063, PCF_REG_CTRL1, &c1, 1) &&
            (c1 & (PCF_CTRL1_STOP | PCF_CTRL1_12H)))
        {
            c1 &= (uint8_t)~(PCF_CTRL1_STOP | PCF_CTRL1_12H);
            i2cWriteReg8(I2C_ADDR_PCF85063, PCF_REG_CTRL1, &c1, 1);
        }
    }
    readNow();
    s_lastRead = millis();
    Serial.printf("[RTC] %s, time %s %02d:%02d\n",
                  s_rtcOk ? "PCF85063 ok" : "PCF85063 NOT FOUND (system-clock fallback)",
                  s_valid ? "valid" : "NOT SET", s_hour, s_min);
}

void clockUpdate()
{
    if (millis() - s_lastRead >= 500)
    {
        s_lastRead = millis();
        readNow();
    }
}

bool clockIsValid() { return s_valid; }

void clockSet(int hour, int minute)
{
    if (s_rtcOk)
    {
        // seconds (writing OS=0 clears the oscillator-stop flag), minutes, hours,
        // day, weekday, month, year -- the date is irrelevant, only H:M is displayed.
        const uint8_t r[7] = {0x00, bin2bcd((uint8_t)minute), bin2bcd((uint8_t)hour),
                              0x01, 0x00, 0x01, 0x26};
        i2cWriteReg8(I2C_ADDR_PCF85063, PCF_REG_SECONDS, r, sizeof(r));
    }
    else
    {
        struct tm tmv = {};
        tmv.tm_year = 126;
        tmv.tm_mon = 0;
        tmv.tm_mday = 1;
        tmv.tm_hour = hour;
        tmv.tm_min = minute;
        time_t t = mktime(&tmv);
        struct timeval tv = {.tv_sec = t, .tv_usec = 0};
        settimeofday(&tv, nullptr);
        s_sysMagic = VALID_MAGIC;
    }
    s_hour = hour;
    s_min = minute;
    s_valid = true;
    s_lastRead = millis();
    Serial.printf("[RTC] time set to %02d:%02d\n", hour, minute);
}

void clockGetHM(int &hour, int &minute)
{
    hour = s_hour;
    minute = s_min;
}
