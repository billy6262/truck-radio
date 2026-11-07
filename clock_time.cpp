// =====================================================================================
//  Clock time keeping implementation.
// =====================================================================================
#include "clock_time.h"

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>

static const uint32_t VALID_MAGIC = 0xC10CC0DEu;
RTC_DATA_ATTR static uint32_t s_validMagic = 0; // retained across deep sleep

void clockBegin()
{
    // Nothing to restore: the system clock persists across deep sleep. On a cold boot
    // s_validMagic is zero, so clockIsValid() reports false until the user sets the time.
}

bool clockIsValid()
{
    return s_validMagic == VALID_MAGIC;
}

void clockSet(int hour, int minute)
{
    struct tm tmv = {};
    tmv.tm_year = 125; // 2025 (date is irrelevant; only H:M is displayed)
    tmv.tm_mon = 0;
    tmv.tm_mday = 1;
    tmv.tm_hour = hour;
    tmv.tm_min = minute;
    tmv.tm_sec = 0;

    time_t t = mktime(&tmv);
    struct timeval tv = {.tv_sec = t, .tv_usec = 0};
    settimeofday(&tv, nullptr);

    s_validMagic = VALID_MAGIC;
}

void clockGetHM(int &hour, int &minute)
{
    time_t now = time(nullptr);
    struct tm local;
    localtime_r(&now, &local);
    hour = local.tm_hour;
    minute = local.tm_min;
}
