// =====================================================================================
//  Power management implementation.
//
//  The unit runs on constant power but tracks the car's switched ACC line via an analog
//  divider on PIN_ACC_SENSE:
//    - While awake, powerUpdate() watches ACC; if it stays off past ACC_OFF_DEBOUNCE_MS
//      (so engine cranking brown-outs don't trip it), the radio enters deep-sleep standby.
//    - Before sleeping, the display board is sent SLEEP over the link and the link TX line
//      is latched HIGH (see display_link.cpp).
//    - Wake sources armed before sleeping:
//        * ext0: ACC line going HIGH (car turned on) -- only armed when ACC is currently
//                off, otherwise it would fire immediately.
//        * ext1: volume-knob push going LOW          -- always armed (manual wake).
// =====================================================================================
#include "power.h"
#include "config.h"
#include "audio_bt.h"
#include "display_link.h"

#include <Arduino.h>
#include <esp_sleep.h>

void powerBegin()
{
    pinMode(PIN_ACC_SENSE, INPUT);
    analogSetPinAttenuation(PIN_ACC_SENSE, ADC_11db); // full-scale ~0..3.1V
}

bool powerAccOn()
{
    return analogReadMilliVolts(PIN_ACC_SENSE) >= ACC_ON_MV;
}

void powerUpdate()
{
    static uint32_t belowSince = 0;
    uint32_t now = millis();
    if (powerAccOn())
    {
        belowSince = 0;
    }
    else
    {
        if (belowSince == 0)
            belowSince = now;
        else if (now - belowSince >= ACC_OFF_DEBOUNCE_MS)
            powerEnterStandby(true);
    }
}

void powerEnterStandby(bool notifyDisplay)
{
    Serial.println("[PWR] entering standby");
    displayLinkSleep(notifyDisplay); // display blanks first, like the old instant screen-off
    audioBtDisconnect();
    delay(150);

    const bool accOn = powerAccOn();

    // The volume knob is active-low (external pull-up, pressed = LOW). Wait for release so
    // ext1 doesn't re-trigger immediately.
    pinMode(PIN_VOL_SW, INPUT);
    uint32_t t0 = millis();
    while (digitalRead(PIN_VOL_SW) == LOW && (millis() - t0) < 5000)
    {
        delay(10);
    }
    delay(50);

    // Always allow a manual wake from the volume-knob push.
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_VOL_SW, ESP_EXT1_WAKEUP_ALL_LOW);

    // Only wake on ACC-high if ACC is currently off; otherwise it would trigger at once.
    if (!accOn)
    {
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PIN_ACC_SENSE), 1);
    }

    Serial.flush();
    esp_deep_sleep_start();
}

bool powerWokeFromStandby()
{
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    return cause == ESP_SLEEP_WAKEUP_EXT0 || cause == ESP_SLEEP_WAKEUP_EXT1;
}
