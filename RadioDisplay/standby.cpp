// =====================================================================================
//  Display-board standby implementation.
// =====================================================================================
#include "standby.h"
#include "config.h"
#include "display_ui.h"
#include "touch_gt911.h"

#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>

void standbyEnter()
{
    Serial.println("[PWR] display standby");
    uiPrepareForSleep(); // blank, panel sleep-in, backlight latched off
    touchSleep();

    Serial1.flush();
    Serial1.end();

    // Wait for the link RX line to sit idle-high (the core stops talking and latches its TX
    // high before it sleeps). Arming the wake while the line is low would wake us at once.
    pinMode(PIN_LINK_RX, INPUT_PULLUP);
    const uint32_t t0 = millis();
    uint32_t highSince = millis();
    while ((millis() - t0) < 2000)
    {
        if (digitalRead(PIN_LINK_RX) == LOW)
            highSince = millis();
        else if ((millis() - highSince) >= 100)
            break;
        delay(2);
    }

    // Keep an internal pull-up on the wake pin through deep sleep (needs the RTC peripheral
    // power domain) so an unplugged/unpowered core can't float it low.
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    rtc_gpio_pullup_en((gpio_num_t)PIN_LINK_RX);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_LINK_RX);
    esp_sleep_enable_ext1_wakeup_io(1ULL << PIN_LINK_RX, ESP_EXT1_WAKEUP_ANY_LOW);

    Serial.flush();
    esp_deep_sleep_start();
}

bool standbyWokeByLink()
{
    return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1;
}
