// =====================================================================================
//  Truck Radio - main sketch
//
//  ESP32-WROOM-32 Bluetooth A2DP radio with a vintage Ford F100 clock face.
//  See config.h for the full pin map, wiring notes, and required Arduino settings.
//
//  Flow:
//    setup() -> init state, clock, display, controls, then start Bluetooth audio.
//    loop()  -> service the encoders/buttons and the display.
//  The volume-knob press puts the device into deep-sleep standby; pressing it again
//  wakes the ESP32, which reboots here and auto-reconnects to the last phone.
// =====================================================================================
#include "config.h"
#include "LGFX_Config.h"
#include "app_mode.h"
#include "track_state.h"
#include "clock_time.h"
#include "display_ui.h"
#include "controls.h"
#include "audio_bt.h"
#include "power.h"

LGFX tft;

void setup()
{
    Serial.begin(115200);

    const bool fromStandby = powerWokeFromStandby();
    Serial.printf("[Radio] boot (%s)\n", fromStandby ? "wake from standby" : "cold start");

    // ACC gate: the radio only runs while the car's ACC line is powered. If it is off at
    // boot (constant power present but key off), go straight back to sleep without spinning
    // up the display or Bluetooth. Sample briefly so an engine-crank dip doesn't false-trip.
    powerBegin();
    {
        bool accOn = false;
        uint32_t t0 = millis();
        while (millis() - t0 < 300)
        {
            if (powerAccOn())
            {
                accOn = true;
                break;
            }
            delay(20);
        }
        if (!accOn)
            powerEnterStandby(); // does not return
    }

    trackStateInit();
    clockBegin();

    uiBegin(&tft);
    controlsBegin();

    audioBtBegin(); // starts the BT stack; auto-reconnect handles wake-from-standby
}

void loop()
{
    static uint32_t lastPing = 0;
    if (millis() - lastPing >= 2000)
    {
        lastPing = millis();
        Serial.printf("[Radio] alive, uptime=%lus, heap=%u\n", millis() / 1000, ESP.getFreeHeap());
    }
    powerUpdate(); // sleeps the radio if ACC turns off
    controlsUpdate();
    uiTick();
    delay(5);
}
