// =====================================================================================
//  Truck Radio - RadioDisplay main sketch (Waveshare ESP32-S3-Touch-LCD-2.8C)
//
//  The display head: vintage Ford F100 round clock face on the 480x480 round panel, touch
//  input, and the clock (on-board PCF85063 RTC). Audio, knobs and power live on the
//  RadioCore board (ESP32-WROOM-32), which talks to this one over UART -- see
//  link_protocol.h. See config.h for the pin map and required Arduino settings.
//
//  Flow:
//    setup() -> I2C + expander, RTC, touch, link, panel + first frame.
//    loop()  -> link RX/heartbeat, RTC poll, touch + rendering.
//  The core sends SLEEP when the key goes off (or the volume knob is pressed); this board
//  then deep-sleeps until the core pulls the link RX line low on its next boot.
// =====================================================================================
#include "config.h"
#include "LGFX_Config.h"
#include "board_io.h"
#include "rtc_clock.h"
#include "touch_gt911.h"
#include "core_link.h"
#include "display_ui.h"
#include "standby.h"

LGFX tft;

void setup()
{
    Serial.begin(115200);
    Serial.printf("[Display] boot (%s)\n", standbyWokeByLink() ? "woken by core" : "cold start");

    boardIoBegin(); // I2C bus + TCA9554: LCD/touch out of reset, chip-selects idle, buzzer off
    clockBegin();
    touchBegin();
    coreLinkBegin(); // start listening early; frames buffer while the panel initialises
    uiBegin(&tft);
}

void loop()
{
    static uint32_t lastPing = 0;
    if (millis() - lastPing >= 2000)
    {
        lastPing = millis();
        Serial.printf("[Display] alive, uptime=%lus, link=%s, heap=%u, psram=%u\n",
                      millis() / 1000, coreLinkOnline() ? "up" : "DOWN",
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    }
    coreLinkUpdate();
    clockUpdate();
    uiTick();
    uiDebugPoll();
    delay(2);
}
