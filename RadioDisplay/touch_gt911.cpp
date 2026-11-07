// =====================================================================================
//  GT911 touch implementation (Arduino Wire, 16-bit register addresses, big-endian).
// =====================================================================================
#include "touch_gt911.h"
#include "config.h"
#include "board_io.h"

#include <Wire.h>

static constexpr uint16_t GT_REG_PRODUCT_ID = 0x8140; // 4 ASCII bytes, e.g. "911"
static constexpr uint16_t GT_REG_STATUS = 0x814E;     // bit7 = buffer ready, bits0-3 = points
static constexpr uint16_t GT_REG_POINT1 = 0x8150;     // x lo, x hi, y lo, y hi

static uint8_t s_addr = 0;
static bool s_down = false;
static int32_t s_x = 0;
static int32_t s_y = 0;
static uint32_t s_lastPoll = 0;

static bool gtWrite(uint16_t reg, const uint8_t *d, size_t n)
{
    Wire.beginTransmission(s_addr);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)(reg & 0xFF));
    if (n)
        Wire.write(d, n);
    return Wire.endTransmission() == 0;
}

static bool gtRead(uint16_t reg, uint8_t *d, size_t n)
{
    Wire.beginTransmission(s_addr);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)(reg & 0xFF));
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom(s_addr, (uint8_t)n) != n)
        return false;
    for (size_t i = 0; i < n; ++i)
        d[i] = (uint8_t)Wire.read();
    return true;
}

bool touchBegin()
{
    pinMode(PIN_TP_INT, INPUT);
    exioWrite(EXIO_TP_RST, false);
    delay(10);
    exioWrite(EXIO_TP_RST, true);
    delay(100); // GT911 needs ~50 ms after reset before it answers on I2C

    s_addr = 0;
    const uint8_t candidates[2] = {0x5D, 0x14};
    for (uint8_t a : candidates)
    {
        if (i2cProbe(a))
        {
            s_addr = a;
            break;
        }
    }
    if (!s_addr)
    {
        Serial.println("[TOUCH] GT911 NOT FOUND");
        return false;
    }

    uint8_t id[4] = {0};
    gtRead(GT_REG_PRODUCT_ID, id, 4);
    Serial.printf("[TOUCH] GT%c%c%c @ 0x%02X\n", id[0] ? id[0] : '?', id[1] ? id[1] : '?',
                  id[2] ? id[2] : '?', s_addr);
    return true;
}

bool touchGet(int32_t &x, int32_t &y)
{
    if (!s_addr)
        return false;

    const uint32_t now = millis();
    if (now - s_lastPoll >= TOUCH_POLL_MS)
    {
        s_lastPoll = now;
        uint8_t st = 0;
        if (gtRead(GT_REG_STATUS, &st, 1) && (st & 0x80))
        {
            const uint8_t n = st & 0x0F;
            uint8_t p[4];
            if (n >= 1 && n <= 5 && gtRead(GT_REG_POINT1, p, 4))
            {
                s_x = (int32_t)(p[0] | (p[1] << 8));
                s_y = (int32_t)(p[2] | (p[3] << 8));
                s_down = true;
            }
            else
            {
                s_down = false; // buffer ready with zero points = finger lifted
            }
            const uint8_t zero = 0;
            gtWrite(GT_REG_STATUS, &zero, 1); // release the buffer for the next report
        }
    }

    if (!s_down)
        return false;

    int32_t tx = s_x, ty = s_y;
#if TOUCH_SWAP_XY
    int32_t t = tx;
    tx = ty;
    ty = t;
#endif
#if TOUCH_INVERT_X
    tx = (SCREEN_W - 1) - tx;
#endif
#if TOUCH_INVERT_Y
    ty = (SCREEN_H - 1) - ty;
#endif
    x = constrain(tx, 0, SCREEN_W - 1);
    y = constrain(ty, 0, SCREEN_H - 1);
    return true;
}

void touchSleep()
{
    exioWrite(EXIO_TP_RST, false);
}
