// =====================================================================================
//  Truck Radio - UART link protocol between the two boards.
//
//    RadioCore    : ESP32-WROOM-32  (Bluetooth A2DP, DAC, encoders, ACC, power master)
//    RadioDisplay : ESP32-S3-Touch-LCD-2.8C (round 480x480 dial, touch, RTC clock)
//
//  !!! This file is shared. An IDENTICAL copy lives in RadioCore/ and RadioDisplay/
//  !!! (Arduino IDE cannot include files across sketch folders). Edit one, copy it to
//  !!! the other, and bump LINK_PROTO_VERSION when the wire format changes.
//
//  Wire format (8N1, LINK_BAUD):
//      [SOF 0xA5] [type] [len] [payload: len bytes] [crc8]
//  crc8 = CRC-8 (poly 0x07, init 0x00) over type, len and payload.
//  A bad CRC or a truncated frame is dropped and the parser re-hunts for SOF, so the
//  link self-heals after noise, a reboot on either side, or a wake pulse.
//
//  Both sides resend their state periodically (core: STATE every 500 ms, TRACK every
//  3 s; display: MODE every 1 s), so a lost frame is corrected without retries.
// =====================================================================================
#pragma once

#include <Arduino.h>

#define LINK_PROTO_VERSION 1
#define LINK_BAUD 115200
#define LINK_SOF 0xA5
#define LINK_MAX_PAYLOAD 250
#define LINK_MAX_TEXT 120 // bytes per title / artist string on the wire

// ---- Core -> Display -----------------------------------------------------------------
enum : uint8_t
{
    MSG_CORE_HELLO = 0x01, // [proto_version]                      sent at boot + on display HELLO
    MSG_STATE = 0x02,      // [flags][volume 0..127]               flags: LINK_F_*
    MSG_TRACK = 0x03,      // [tlen][title..][alen][artist..]      UTF-8, not NUL-terminated
    MSG_VOLUME = 0x04,     // [volume 0..127]                      knob moved -> flash overlay
    MSG_INPUT = 0x05,      // [src][kind][delta int8]              forwarded knob event
    MSG_SLEEP = 0x06,      // []                                   enter standby now
};

// ---- Display -> Core -----------------------------------------------------------------
enum : uint8_t
{
    MSG_DISP_HELLO = 0x81, // [proto_version]                      display booted, wants a full sync
    MSG_MODE = 0x82,       // [mode]                               UI mode (LINK_MODE_*), on change + 1 s
    MSG_CMD = 0x83,        // [cmd]                                LINK_CMD_*
    MSG_SLEEP_ACK = 0x84,  // []                                   display is going to sleep
};

// MSG_STATE flags
#define LINK_F_CONNECTED 0x01
#define LINK_F_PLAYING 0x02

// MSG_MODE values
enum : uint8_t
{
    LINK_MODE_CLOCK = 0,    // knobs drive audio on the core
    LINK_MODE_SET_TIME = 1, // knobs are forwarded to the display (hour / minute / done / cancel)
};

// MSG_INPUT src / kind
enum : uint8_t
{
    LINK_SRC_VOL = 0,
    LINK_SRC_TRK = 1,
};
enum : uint8_t
{
    LINK_KIND_ROTATE = 0, // delta = detents (+cw / -ccw)
    LINK_KIND_SHORT = 1,  // short press
    LINK_KIND_LONG = 2,   // long press (fires while held)
};

// MSG_CMD values
enum : uint8_t
{
    LINK_CMD_PLAY_PAUSE = 1,
    LINK_CMD_NEXT = 2,
    LINK_CMD_PREV = 3,
};

// ---- CRC-8 (poly 0x07) ----------------------------------------------------------------
static inline uint8_t linkCrc8(uint8_t crc, uint8_t b)
{
    crc ^= b;
    for (uint8_t i = 0; i < 8; ++i)
        crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    return crc;
}

// ---- Frame writer ---------------------------------------------------------------------
static inline void linkSend(Print &out, uint8_t type, const uint8_t *payload, uint8_t len)
{
    if (len > LINK_MAX_PAYLOAD)
        return;
    uint8_t hdr[3] = {LINK_SOF, type, len};
    uint8_t crc = 0;
    crc = linkCrc8(crc, type);
    crc = linkCrc8(crc, len);
    for (uint8_t i = 0; i < len; ++i)
        crc = linkCrc8(crc, payload[i]);
    out.write(hdr, 3);
    if (len)
        out.write(payload, len);
    out.write(crc);
}

// Truncate a UTF-8 string to at most maxBytes without splitting a multi-byte character.
static inline uint8_t linkUtf8Fit(const char *s, size_t n, uint8_t maxBytes)
{
    if (n <= maxBytes)
        return (uint8_t)n;
    size_t cut = maxBytes;
    while (cut > 0 && (((uint8_t)s[cut]) & 0xC0) == 0x80) // s[cut] is a continuation byte
        --cut;
    return (uint8_t)cut;
}

// ---- Frame parser ---------------------------------------------------------------------
//  Feed one byte at a time; feed() returns true when a complete, CRC-valid frame is ready.
//  type()/len()/data() then describe that frame until the next feed().
class LinkParser
{
public:
    bool feed(uint8_t b)
    {
        switch (_st)
        {
        case S_SOF:
            if (b == LINK_SOF)
                _st = S_TYPE;
            return false;
        case S_TYPE:
            _type = b;
            _crc = linkCrc8(0, b);
            _st = S_LEN;
            return false;
        case S_LEN:
            if (b > LINK_MAX_PAYLOAD)
            {
                ++_errors;
                _st = S_SOF;
                return false;
            }
            _len = b;
            _idx = 0;
            _crc = linkCrc8(_crc, b);
            _st = _len ? S_DATA : S_CRC;
            return false;
        case S_DATA:
            _buf[_idx++] = b;
            _crc = linkCrc8(_crc, b);
            if (_idx >= _len)
                _st = S_CRC;
            return false;
        case S_CRC:
        default:
            _st = S_SOF;
            if (b == _crc)
                return true;
            ++_errors;
            return false;
        }
    }

    uint8_t type() const { return _type; }
    uint8_t len() const { return _len; }
    const uint8_t *data() const { return _buf; }
    uint32_t errors() const { return _errors; }

private:
    enum State : uint8_t
    {
        S_SOF,
        S_TYPE,
        S_LEN,
        S_DATA,
        S_CRC
    };
    State _st = S_SOF;
    uint8_t _type = 0;
    uint8_t _len = 0;
    uint8_t _idx = 0;
    uint8_t _crc = 0;
    uint32_t _errors = 0;
    uint8_t _buf[LINK_MAX_PAYLOAD];
};
