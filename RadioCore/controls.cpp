// =====================================================================================
//  Controls implementation.
//
//  The knobs live on the core board. Routing depends on the display's UI mode, which the
//  display reports over the link (displayLinkUiMode()):
//    CLOCK    : knobs drive audio here directly (so audio control keeps working even if
//               the display is down). Track long-press is forwarded -> display opens set-time.
//    SET_TIME : every knob event is forwarded to the display (hour / minute / done / cancel).
// =====================================================================================
#include "controls.h"
#include "config.h"
#include "link_protocol.h"
#include "display_link.h"
#include "audio_bt.h"
#include "power.h"

#include <Arduino.h>
#include <ESP32Encoder.h>
#include <esp_log.h>

static ESP32Encoder volEnc;
static ESP32Encoder trkEnc;
static long s_volLast = 0;
static long s_trkLast = 0;
static uint32_t s_lastSkipMs = 0;
static bool s_skipped = false; // no skip yet since boot, so the first turn is never blocked

// ---- Debounced push button with short/long press detection ---------------------------
enum BtnEvent
{
    BTN_NONE,
    BTN_SHORT,
    BTN_LONG
};

struct Button
{
    uint8_t pin;
    bool stable = true; // external pull-up: released = HIGH = true
    bool lastRead = true;
    uint32_t lastEdge = 0;
    uint32_t pressTime = 0;
    bool longFired = false;
};

static Button volBtn{PIN_VOL_SW};
static Button trkBtn{PIN_TRK_SW};

static BtnEvent pollButton(Button &b)
{
    bool raw = digitalRead(b.pin); // HIGH = released, LOW = pressed
    uint32_t now = millis();

    if (raw != b.lastRead)
    {
        b.lastRead = raw;
        b.lastEdge = now;
    }

    BtnEvent ev = BTN_NONE;
    if ((now - b.lastEdge) >= BTN_DEBOUNCE_MS && raw != b.stable)
    {
        b.stable = raw;
        if (!b.stable)
        { // just pressed
            b.pressTime = now;
            b.longFired = false;
        }
        else
        { // just released
            if (!b.longFired)
                ev = BTN_SHORT;
        }
    }

    // long press fires while still held
    if (!b.stable && !b.longFired && (now - b.pressTime) >= BTN_LONGPRESS_MS)
    {
        b.longFired = true;
        ev = BTN_LONG;
    }
    return ev;
}

// ---- Encoder detent extraction -------------------------------------------------------
static int takeDetents(ESP32Encoder &enc, long &last)
{
    long count = enc.getCount();
    long diff = count - last;
    int steps = (int)(diff / ENC_COUNTS_PER_DETENT);
    if (steps != 0)
    {
        last += (long)steps * ENC_COUNTS_PER_DETENT; // keep the remainder
    }
    return steps;
}

static int8_t clampI8(int v)
{
    if (v > 127)
        return 127;
    if (v < -127)
        return -127;
    return (int8_t)v;
}

static void forwardButton(uint8_t src, BtnEvent ev)
{
    if (ev == BTN_SHORT)
        displayLinkSendInput(src, LINK_KIND_SHORT, 0);
    else if (ev == BTN_LONG)
        displayLinkSendInput(src, LINK_KIND_LONG, 0);
}

// ------------------------------------------------------------------ public ------------
void controlsBegin()
{
    // Encoder channels sit on input-only pins with EXTERNAL pull-ups.
    ESP32Encoder::useInternalWeakPullResistors = puType::none;
    // Even so, the ESP-IDF pulse-counter driver tries to enable an internal pull-up on every
    // channel pin. GPIO34-39 have none, so it logs a harmless "input-only pad has no internal
    // PU" error per pin (6 at boot). Mute the gpio log tag just for the attach.
    const esp_log_level_t gpioLogLevel = esp_log_level_get("gpio");
    esp_log_level_set("gpio", ESP_LOG_NONE);
    volEnc.attachFullQuad(PIN_VOL_A, PIN_VOL_B);
    trkEnc.attachFullQuad(PIN_TRK_A, PIN_TRK_B);
    esp_log_level_set("gpio", gpioLogLevel);
    volEnc.clearCount();
    trkEnc.clearCount();
    s_volLast = 0;
    s_trkLast = 0;

    pinMode(PIN_VOL_SW, INPUT); // external pull-up (input-only pin, no internal pull)
    pinMode(PIN_TRK_SW, INPUT);
}

void controlsUpdate()
{
    int volSteps = takeDetents(volEnc, s_volLast);
    int trkSteps = takeDetents(trkEnc, s_trkLast);
    BtnEvent volEv = pollButton(volBtn);
    BtnEvent trkEv = pollButton(trkBtn);

    // Raw knob activity, logged regardless of mode, to confirm the encoders/buttons read.
    if (volSteps != 0)
        Serial.printf("[CTRL] vol knob rotate %+d detent(s)\n", volSteps);
    if (trkSteps != 0)
        Serial.printf("[CTRL] track knob rotate %+d detent(s)\n", trkSteps);
    if (volEv == BTN_SHORT)
        Serial.println("[CTRL] vol knob SHORT press");
    else if (volEv == BTN_LONG)
        Serial.println("[CTRL] vol knob LONG press");
    if (trkEv == BTN_SHORT)
        Serial.println("[CTRL] track knob SHORT press");
    else if (trkEv == BTN_LONG)
        Serial.println("[CTRL] track knob LONG press");

    if (displayLinkUiMode() == LINK_MODE_CLOCK)
    {
        if (volSteps != 0)
        {
            audioBtAdjustVolume(volSteps * VOL_STEP);
            displayLinkSendVolume(audioBtGetVolume());
        }
        // One skip per turn: after a skip, any track detents within TRK_SKIP_LOCKOUT_MS are
        // dropped (not queued), so a single flick that crosses several detents, or contact
        // bounce, can't skip more than one track.
        if (trkSteps != 0)
        {
            uint32_t now = millis();
            if (!s_skipped || (now - s_lastSkipMs) >= TRK_SKIP_LOCKOUT_MS)
            {
                if (trkSteps > 0)
                    audioBtNext();
                else
                    audioBtPrev();
                s_lastSkipMs = now;
                s_skipped = true;
            }
            else
            {
                Serial.printf("[CTRL] track skip ignored (%lu ms since last)\n",
                              (unsigned long)(now - s_lastSkipMs));
            }
        }

        if (trkEv == BTN_SHORT)
            audioBtTogglePlayPause();
        if (trkEv == BTN_LONG)
            displayLinkSendInput(LINK_SRC_TRK, LINK_KIND_LONG, 0); // display opens set-time
        if (volEv == BTN_SHORT)
            powerEnterStandby(true); // does not return (deep sleep)
    }
    else
    { // LINK_MODE_SET_TIME: the display owns the knobs (track = hour, volume = minute)
        if (trkSteps != 0)
            displayLinkSendInput(LINK_SRC_TRK, LINK_KIND_ROTATE, clampI8(trkSteps));
        if (volSteps != 0)
            displayLinkSendInput(LINK_SRC_VOL, LINK_KIND_ROTATE, clampI8(volSteps));
        forwardButton(LINK_SRC_TRK, trkEv); // short = save & exit
        forwardButton(LINK_SRC_VOL, volEv); // short = cancel
    }
}
