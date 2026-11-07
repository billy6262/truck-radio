// =====================================================================================
//  Display side of the UART link implementation.
// =====================================================================================
#include "core_link.h"
#include "config.h"
#include "link_protocol.h"
#include "app_mode.h"
#include "display_ui.h"
#include "standby.h"

#include <driver/rtc_io.h>

static HardwareSerial &s_uart = Serial1;
static LinkParser s_parser;
static CoreState s_state;

static bool s_heard = false;
static uint32_t s_lastRxMs = 0;
static uint32_t s_beginMs = 0;
static uint32_t s_lastHelloMs = 0;
static uint32_t s_lastModeMs = 0;

// ------------------------------------------------------------------ outbound ----------
static void sendHello()
{
    uint8_t v = LINK_PROTO_VERSION;
    linkSend(s_uart, MSG_DISP_HELLO, &v, 1);
    s_lastHelloMs = millis();
}

void coreLinkSendMode(uint8_t mode)
{
    linkSend(s_uart, MSG_MODE, &mode, 1);
    s_lastModeMs = millis();
}

void coreLinkSendCmd(uint8_t cmd)
{
    linkSend(s_uart, MSG_CMD, &cmd, 1);
}

// ------------------------------------------------------------------ inbound -----------
static void copyText(String &dst, const uint8_t *src, uint8_t n)
{
    char buf[LINK_MAX_TEXT + 1];
    if (n > LINK_MAX_TEXT)
        n = LINK_MAX_TEXT;
    memcpy(buf, src, n);
    buf[n] = '\0';
    dst = buf;
}

static void handleFrame(uint8_t type, const uint8_t *d, uint8_t len)
{
    s_lastRxMs = millis();
    if (!s_heard)
    {
        s_heard = true;
        Serial.println("[LINK] core link up");
    }

    switch (type)
    {
    case MSG_CORE_HELLO:
        Serial.printf("[LINK] core hello (proto v%u%s)\n", len ? d[0] : 0,
                      (len && d[0] == LINK_PROTO_VERSION) ? "" : " - VERSION MISMATCH");
        coreLinkSendMode((uint8_t)g_mode);
        break;

    case MSG_STATE:
        if (len >= 2)
        {
            s_state.connected = d[0] & LINK_F_CONNECTED;
            s_state.playing = d[0] & LINK_F_PLAYING;
            s_state.volume = d[1];
        }
        break;

    case MSG_TRACK:
    {
        if (len < 2)
            break;
        const uint8_t tl = d[0];
        if (1u + tl + 1u > len)
            break;
        const uint8_t al = d[1 + tl];
        if (2u + tl + al > len)
            break;
        copyText(s_state.title, d + 1, tl);
        copyText(s_state.artist, d + 2 + tl, al);
        break;
    }

    case MSG_VOLUME:
        if (len >= 1)
        {
            s_state.volume = d[0];
            uiNotifyVolume(d[0]);
        }
        break;

    case MSG_INPUT:
        if (len >= 3)
            uiHandleInput(d[0], d[1], (int8_t)d[2]);
        break;

    case MSG_SLEEP:
        Serial.println("[LINK] core says SLEEP");
        linkSend(s_uart, MSG_SLEEP_ACK, nullptr, 0);
        s_uart.flush();
        standbyEnter(); // does not return
        break;

    default:
        break;
    }
}

// ------------------------------------------------------------------ public ------------
void coreLinkBegin()
{
    // After an ext1 wake the RX pad is still muxed to the RTC domain (it was the wake pin),
    // and the UART driver doesn't undo that -- hand it back to the digital GPIO matrix.
    rtc_gpio_deinit((gpio_num_t)PIN_LINK_RX);

    s_uart.setRxBufferSize(1024);
    s_uart.begin(LINK_BAUD, SERIAL_8N1, PIN_LINK_RX, PIN_LINK_TX);
    s_beginMs = millis();
    Serial.printf("[LINK] UART1 up: RX=%d TX=%d @ %d baud\n", PIN_LINK_RX, PIN_LINK_TX, LINK_BAUD);
}

void coreLinkUpdate()
{
    while (s_uart.available() > 0)
    {
        if (s_parser.feed((uint8_t)s_uart.read()))
            handleFrame(s_parser.type(), s_parser.data(), s_parser.len());
    }

    const uint32_t now = millis();
    const bool online = coreLinkOnline();

    if (!online && (now - s_lastHelloMs) >= LINK_HELLO_PERIOD_MS)
        sendHello(); // ask for a full sync as soon as the core is listening
    if (online && (now - s_lastModeMs) >= LINK_MODE_PERIOD_MS)
        coreLinkSendMode((uint8_t)g_mode); // heartbeat

#if LINK_LOST_SLEEP_MS > 0
    // Core asleep / unplugged / dead: don't sit there with the backlight on. The core's
    // wake pulse on our RX line brings us back.
    const uint32_t since = s_heard ? s_lastRxMs : s_beginMs;
    if ((now - since) >= LINK_LOST_SLEEP_MS)
    {
        Serial.println("[LINK] core silent too long -> standby");
        standbyEnter(); // does not return
    }
#endif
}

bool coreLinkOnline()
{
    return s_heard && (millis() - s_lastRxMs) < LINK_OFFLINE_MS;
}

const CoreState &coreLinkState() { return s_state; }
