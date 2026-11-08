// =====================================================================================
//  Truck Radio - RadioCore main sketch (ESP32-WROOM-32)
//
//  The radio core: Bluetooth A2DP sink -> I2S DAC, AVRCP metadata/transport/volume, both
//  rotary encoders, ACC sense and the sleep/wake logic. The round dial UI runs on a second
//  board (RadioDisplay, ESP32-S3-Touch-LCD-2.8C) connected over UART -- see link_protocol.h.
//  See config.h for the pin map, wiring notes, and required Arduino settings.
//
//  Flow:
//    setup() -> ACC boot gate, then link (wakes the display), controls, Bluetooth audio.
//    loop()  -> ACC watch, encoders/buttons, link RX + state push to the display.
//  The volume-knob press (or ACC off) puts both boards into deep-sleep standby; ACC on or
//  a volume-knob press wakes this board, which reboots here, wakes the display, and
//  auto-reconnects to the last phone.
// =====================================================================================
#include "config.h"
#include "track_state.h"
#include "controls.h"
#include "audio_bt.h"
#include "power.h"
#include "display_link.h"

void setup()
{
    Serial.begin(115200);

    const bool fromStandby = powerWokeFromStandby();
    Serial.printf("[Radio] core boot (%s)\n", fromStandby ? "wake from standby" : "cold start");

    // ACC gate: the radio only runs while the car's ACC line is powered. If it is off at
    // boot (constant power present but key off), go straight back to sleep without spinning
    // up Bluetooth. Sample briefly so an engine-crank dip doesn't false-trip.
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
        {
            // Cold start: the display powered up with us and is awake -> tell it to sleep.
            // Wake from standby (knob pressed with the key off): the display is still
            // asleep -> leave it alone.
            displayLinkBegin(false);
            powerEnterStandby(!fromStandby); // does not return
        }
    }

    trackStateInit();
    displayLinkBegin(true); // wake pulse: boots the display if it was in standby
    controlsBegin();

    audioBtBegin(); // starts the BT stack; auto-reconnect handles wake-from-standby
}

void loop()
{
    static uint32_t lastPing = 0;
    if (millis() - lastPing >= 2000)
    {
        lastPing = millis();
        Serial.printf("[Radio] alive, uptime=%lus, heap=%u\n", millis() / 1000,
                      (unsigned)ESP.getFreeHeap());
    }
    powerUpdate(); // sleeps the radio if ACC turns off
    controlsUpdate();
    displayLinkUpdate();
    delay(5);
}
