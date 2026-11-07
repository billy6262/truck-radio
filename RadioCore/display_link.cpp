// =====================================================================================
//  Core side of the UART link implementation.
// =====================================================================================
#include "display_link.h"
#include "config.h"
#include "link_protocol.h"
#include "track_state.h"
#include "audio_bt.h"

#include <driver/gpio.h>

static HardwareSerial &s_uart = Serial2;
static LinkParser s_parser;

static uint8_t s_uiMode = LINK_MODE_CLOCK;
static uint32_t s_lastRxMs = 0;
static bool s_sleepAck = false;

static bool s_forceSync = true;
static uint32_t s_lastRev = 0;
static uint32_t s_lastStateMs = 0;
static uint32_t s_lastTrackMs = 0;
static String s_sentTitle;
static String s_sentArtist;

// ------------------------------------------------------------------ outbound ----------
static void sendCoreHello()
{
    uint8_t v = LINK_PROTO_VERSION;
    linkSend(s_uart, MSG_CORE_HELLO, &v, 1);
}

static void sendState(const TrackInfo &t)
{
    uint8_t p[2];
    p[0] = (t.connected ? LINK_F_CONNECTED : 0) | (t.playing ? LINK_F_PLAYING : 0);
    p[1] = t.volume;
    linkSend(s_uart, MSG_STATE, p, sizeof(p));
    s_lastStateMs = millis();
}

static void sendTrack(const TrackInfo &t)
{
    uint8_t p[2 + 2 * LINK_MAX_TEXT];
    uint8_t tl = linkUtf8Fit(t.title.c_str(), t.title.length(), LINK_MAX_TEXT);
    uint8_t al = linkUtf8Fit(t.artist.c_str(), t.artist.length(), LINK_MAX_TEXT);
    size_t n = 0;
    p[n++] = tl;
    memcpy(p + n, t.title.c_str(), tl);
    n += tl;
    p[n++] = al;
    memcpy(p + n, t.artist.c_str(), al);
    n += al;
    linkSend(s_uart, MSG_TRACK, p, (uint8_t)n);
    s_sentTitle = t.title;
    s_sentArtist = t.artist;
    s_lastTrackMs = millis();
}

void displayLinkSendVolume(uint8_t volume)
{
    linkSend(s_uart, MSG_VOLUME, &volume, 1);
}

void displayLinkSendInput(uint8_t src, uint8_t kind, int8_t delta)
{
    uint8_t p[3] = {src, kind, (uint8_t)delta};
    linkSend(s_uart, MSG_INPUT, p, sizeof(p));
}

// ------------------------------------------------------------------ inbound -----------
static void handleFrame(uint8_t type, const uint8_t *d, uint8_t len, bool sleepOnly)
{
    s_lastRxMs = millis();

    if (type == MSG_SLEEP_ACK)
    {
        s_sleepAck = true;
        return;
    }
    if (sleepOnly)
        return; // shutting down: ignore everything except the ACK

    switch (type)
    {
    case MSG_DISP_HELLO:
        Serial.printf("[LINK] display hello (proto v%u%s)\n", len ? d[0] : 0,
                      (len && d[0] == LINK_PROTO_VERSION) ? "" : " - VERSION MISMATCH");
        s_forceSync = true;
        break;

    case MSG_MODE:
        if (len >= 1 && d[0] <= LINK_MODE_SET_TIME && d[0] != s_uiMode)
        {
            s_uiMode = d[0];
            Serial.printf("[LINK] display mode -> %s\n",
                          s_uiMode == LINK_MODE_SET_TIME ? "SET_TIME" : "CLOCK");
        }
        break;

    case MSG_CMD:
        if (len < 1)
            break;
        Serial.printf("[LINK] display cmd %u\n", d[0]);
        switch (d[0])
        {
        case LINK_CMD_PLAY_PAUSE:
            audioBtTogglePlayPause();
            break;
        case LINK_CMD_NEXT:
            audioBtNext();
            break;
        case LINK_CMD_PREV:
            audioBtPrev();
            break;
        default:
            break;
        }
        break;

    default:
        break;
    }
}

static void pollRx(bool sleepOnly)
{
    while (s_uart.available() > 0)
    {
        if (s_parser.feed((uint8_t)s_uart.read()))
            handleFrame(s_parser.type(), s_parser.data(), s_parser.len(), sleepOnly);
    }
}

// ------------------------------------------------------------------ public ------------
void displayLinkBegin(bool wakeDisplay)
{
    // Drive TX high BEFORE releasing the deep-sleep latch from the previous standby, so the
    // release itself can't glitch the line low and wake the display by accident.
    pinMode(PIN_LINK_TX, OUTPUT);
    digitalWrite(PIN_LINK_TX, HIGH);
    gpio_hold_dis((gpio_num_t)PIN_LINK_TX);
    gpio_deep_sleep_hold_dis();

    if (wakeDisplay)
    {
        // A held-low line wakes the display from deep sleep (ext1 on its RX pin). If the
        // display is already awake this just looks like a break and is ignored.
        digitalWrite(PIN_LINK_TX, LOW);
        delay(LINK_WAKE_PULSE_MS);
        digitalWrite(PIN_LINK_TX, HIGH);
        delay(2);
    }

    s_uart.setRxBufferSize(512);
    s_uart.begin(LINK_BAUD, SERIAL_8N1, PIN_LINK_RX, PIN_LINK_TX);
    s_lastRxMs = millis();
    s_forceSync = true;
    Serial.printf("[LINK] UART2 up: TX=%d RX=%d @ %d baud%s\n", PIN_LINK_TX, PIN_LINK_RX,
                  LINK_BAUD, wakeDisplay ? " (wake pulse sent)" : "");
}

void displayLinkUpdate()
{
    pollRx(false);
    const uint32_t now = millis();

    // If the display goes silent while in set-time, hand the knobs back to audio.
    if (s_uiMode != LINK_MODE_CLOCK && (now - s_lastRxMs) > LINK_DISPLAY_TIMEOUT_MS)
    {
        s_uiMode = LINK_MODE_CLOCK;
        Serial.println("[LINK] display silent -> knobs back to CLOCK mode");
    }

    const uint32_t rev = trackRevision();
    const bool stateDue = s_forceSync || rev != s_lastRev ||
                          (now - s_lastStateMs) >= LINK_STATE_PERIOD_MS;
    const bool trackDue = (now - s_lastTrackMs) >= LINK_TRACK_PERIOD_MS;
    if (!stateDue && !trackDue)
        return;

    TrackInfo t = trackGetCopy();
    if (s_forceSync)
        sendCoreHello();
    if (stateDue)
        sendState(t);
    if (s_forceSync || trackDue || t.title != s_sentTitle || t.artist != s_sentArtist)
        sendTrack(t);

    s_lastRev = rev;
    s_forceSync = false;
}

uint8_t displayLinkUiMode() { return s_uiMode; }

void displayLinkSleep(bool notifyDisplay)
{
    if (notifyDisplay)
    {
        s_sleepAck = false;
        const uint32_t t0 = millis();
        uint32_t lastSend = 0;
        bool sent = false;
        while (!s_sleepAck && (millis() - t0) < LINK_SLEEP_ACK_WAIT_MS)
        {
            if (!sent || (millis() - lastSend) >= 150)
            {
                linkSend(s_uart, MSG_SLEEP, nullptr, 0);
                lastSend = millis();
                sent = true;
            }
            pollRx(true);
            delay(5);
        }
        Serial.printf("[LINK] display sleep %s\n", s_sleepAck ? "acknowledged" : "NOT acknowledged");
    }

    s_uart.flush();
    s_uart.end();

    // Hold the TX line idle-high through deep sleep (GPIO18 is a digital pad, so this
    // needs gpio_deep_sleep_hold_en()).
    pinMode(PIN_LINK_TX, OUTPUT);
    digitalWrite(PIN_LINK_TX, HIGH);
    gpio_hold_en((gpio_num_t)PIN_LINK_TX);
    gpio_deep_sleep_hold_en();
}
