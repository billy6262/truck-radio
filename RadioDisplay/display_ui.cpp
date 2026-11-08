// =====================================================================================
//  Display UI implementation (480x480 round panel).
//
//  Layout (scaled ~1.57x from the original 320x480 single-board layout, R 150 -> 236):
//    - Round black face inside a thin gold bezel; anything outside the circle is hidden by
//      the round glass.
//    - Warm-white minute ticks and vintage serif numerals.
//    - Red hour + minute hands (no second hand) sweep to the rim; their hubs are hidden
//      under a central ivory medallion with a red ring.
//    - The medallion shows the current track title (line 1) and artist (line 2),
//      horizontally scrolling when too long, plus a small play/pause glyph above them.
//    - Volume: when the volume knob moves, a 270-degree red gauge sweeps over the bezel
//      and "VOL nn%" briefly replaces the artist line.
//
//  Rendering: the static face (frame, bezel, ticks, numerals) is drawn once into a PSRAM
//  sprite. On each minute change it is copied into a second PSRAM "compose" sprite, the
//  hands and medallion are drawn on top, and the finished frame is pushed to the panel in
//  one go (no flicker). Track text scrolling redraws just the two small medallion bands via
//  a reusable sprite, so it stays smooth and never disturbs the hands. If PSRAM sprites
//  can't be allocated, everything falls back to drawing straight to the panel.
// =====================================================================================
#include "display_ui.h"
#include "LGFX_Config.h"
#include "config.h"
#include "app_mode.h"
#include "link_protocol.h"
#include "core_link.h"
#include "rtc_clock.h"
#include "touch_gt911.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <math.h>

static_assert((int)MODE_CLOCK == (int)LINK_MODE_CLOCK && (int)MODE_SET_TIME == (int)LINK_MODE_SET_TIME,
              "AppMode values must match LINK_MODE_*");

// ---- Global UI mode ------------------------------------------------------------------
volatile AppMode g_mode = MODE_CLOCK;

using Gfx = lgfx::LovyanGFX; // common base of the panel device and sprites

// ---- Colour palette (1957/59 Ford F100 radio) ----------------------------------------
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
static constexpr uint16_t C_CREAM = RGB565(0xEC, 0xE1, 0xC4);     // medallion face
static constexpr uint16_t C_INK = RGB565(0x34, 0x27, 0x18);       // text / hand outline
static constexpr uint16_t C_INK2 = RGB565(0x6A, 0x57, 0x3C);      // secondary text
static constexpr uint16_t C_RED = RGB565(0xC2, 0x1A, 0x12);       // hands / accents
static constexpr uint16_t C_GOLD = RGB565(0xA9, 0x86, 0x3A);      // trim ring
static constexpr uint16_t C_FRAME = RGB565(0x12, 0x0E, 0x0A);     // outside the dial
static constexpr uint16_t C_BLACK = RGB565(0x00, 0x00, 0x00);     // dial face
static constexpr uint16_t C_WARMWHITE = RGB565(0xFA, 0xF0, 0xDC); // numerals / hash marks
static constexpr uint16_t C_GAUGE = RGB565(0x34, 0x27, 0x18);     // unfilled volume gauge

// ---- Geometry ------------------------------------------------------------------------
static constexpr int BEZEL_W = 6;              // gold ring width
static constexpr int TICK_OUT = CLOCK_R - 19;  // outer end of the minute ticks
static constexpr int TICK_MAJOR_IN = CLOCK_R - 41;
static constexpr int TICK_MINOR_IN = CLOCK_R - 28;
static constexpr int NUM_R = 192;              // numeral ring radius
static constexpr int HUB_R = 120;              // central medallion radius (red ring outside edge)
static constexpr int HUB_RING_W = 5;           // red ring width
static constexpr int MIN_HAND = 176;           // minute hand length
static constexpr int HR_HAND = 157;            // hour hand length
static constexpr int HAND_HW_OUTLINE = 28;     // hour-hand dark outline half-width
static constexpr int HAND_HW = 19;             // hand half-width at the base
static constexpr int GLYPH_Y = CLOCK_CY - 71;  // play/pause glyph centre
static constexpr int GLYPH_R = 19;
static constexpr int BAND_W = 204;             // medallion text band width
static constexpr int BAND_H = 40;              // medallion text band height
static constexpr int BAND_GAP = 44;            // gap between scrolled copies
static constexpr int TITLE_Y = CLOCK_CY - 35;  // top-left Y of title band
static constexpr int ARTIST_Y = CLOCK_CY + 9;  // top-left Y of artist band
static constexpr int BAND_X = CLOCK_CX - BAND_W / 2;
//  Volume gauge: drawn over the bezel ring, 270 degrees clockwise from 7:30 to 4:30.
//  LovyanGFX arc angles: 0 = 3 o'clock, increasing clockwise.
static constexpr int VOL_ARC_IN = CLOCK_R - 10;
static constexpr float VOL_ARC_START = 135.0f;
static constexpr float VOL_ARC_SWEEP = 270.0f;

// ---- State ---------------------------------------------------------------------------
static LGFX *g = nullptr;
static lgfx::LGFX_Sprite s_face;  // static dial, PSRAM
static lgfx::LGFX_Sprite s_frame; // compose buffer, PSRAM
static lgfx::LGFX_Sprite band;    // medallion text band, internal RAM
static bool s_faceOk = false;
static bool s_frameOk = false;
static bool bandOk = false;

static int s_lastMin = -1;
static int s_lastHour = -1;
static bool s_lastPlaying = false;
static bool s_lastConnected = false;
static bool s_lastValid = true;

static String s_lastTitle;
static String s_lastArtist;
static int s_titleScroll = 0;
static int s_artistScroll = 0;
static uint32_t s_lastScrollMs = 0;

static uint32_t s_volOverlayUntil = 0;
static uint8_t s_volValue = 0;
static int s_arcShownVol = -1; // volume currently drawn on the bezel, -1 = bezel is plain

// time-set working values
static int s_setH = 12;
static int s_setM = 0;
static bool s_setDirty = true;
static bool s_wasTouched = false;
static uint32_t s_touchStart = 0; // press start for tap vs tap-and-hold
static bool s_longFired = false;  // set-time already opened for this touch

// ------------------------------------------------------------------ helpers -----------
static bool volOverlayOn() { return (int32_t)(s_volOverlayUntil - millis()) > 0; }

static void setMode(AppMode m)
{
    g_mode = m;
    coreLinkSendMode((uint8_t)m);
}

static void currentHM(int &h, int &m)
{
    if (clockIsValid())
        clockGetHM(h, m);
    else
    {
        h = 12;
        m = 0;
    }
}

// Draw a tapered hand from the centre outwards; the base is hidden by the medallion.
static void drawHand(Gfx &d, float angleDeg, int len, int halfWidth, uint16_t color)
{
    float a = angleDeg * (float)M_PI / 180.0f;
    float sx = sinf(a), cy = -cosf(a);
    float px = -cy, py = sx; // unit perpendicular
    int tipX = CLOCK_CX + (int)lroundf(len * sx);
    int tipY = CLOCK_CY + (int)lroundf(len * cy);
    int b1x = CLOCK_CX + (int)lroundf(px * halfWidth);
    int b1y = CLOCK_CY + (int)lroundf(py * halfWidth);
    int b2x = CLOCK_CX - (int)lroundf(px * halfWidth);
    int b2y = CLOCK_CY - (int)lroundf(py * halfWidth);
    d.fillTriangle(b1x, b1y, b2x, b2y, tipX, tipY, color);
}

static void drawBezel(Gfx &d)
{
    d.fillArc(CLOCK_CX, CLOCK_CY, CLOCK_R, CLOCK_R - BEZEL_W + 1, 0, 360, C_GOLD);
}

// Plain bezel back over the volume gauge area (same primitives as the face, so the
// restore is pixel-identical).
static void restoreBezel(Gfx &d)
{
    drawBezel(d);
    d.fillArc(CLOCK_CX, CLOCK_CY, CLOCK_R - BEZEL_W, VOL_ARC_IN, 0, 360, C_BLACK);
}

static void drawVolumeArc(Gfx &d, uint8_t vol)
{
    d.fillArc(CLOCK_CX, CLOCK_CY, CLOCK_R, VOL_ARC_IN, VOL_ARC_START,
              VOL_ARC_START + VOL_ARC_SWEEP, C_GAUGE);
    if (vol > 0)
        d.fillArc(CLOCK_CX, CLOCK_CY, CLOCK_R, VOL_ARC_IN, VOL_ARC_START,
                  VOL_ARC_START + VOL_ARC_SWEEP * vol / VOL_MAX, C_RED);
}

static void drawFaceBase(Gfx &d)
{
    d.fillScreen(C_FRAME);
    d.fillCircle(CLOCK_CX, CLOCK_CY, CLOCK_R, C_BLACK);
    drawBezel(d);
}

static void drawDialStatic(Gfx &d)
{
    drawFaceBase(d);

    // minute ticks
    for (int i = 0; i < 60; ++i)
    {
        float a = i * 6.0f * (float)M_PI / 180.0f;
        bool major = (i % 5) == 0;
        int rIn = major ? TICK_MAJOR_IN : TICK_MINOR_IN;
        int x0 = CLOCK_CX + (int)lroundf(rIn * sinf(a));
        int y0 = CLOCK_CY - (int)lroundf(rIn * cosf(a));
        int x1 = CLOCK_CX + (int)lroundf(TICK_OUT * sinf(a));
        int y1 = CLOCK_CY - (int)lroundf(TICK_OUT * cosf(a));
        d.drawWideLine(x0, y0, x1, y1, major ? 5 : 2, C_WARMWHITE);
    }

    // vintage serif numerals 1..12
    d.setTextColor(C_WARMWHITE, C_BLACK);
    d.setFont(&fonts::FreeSerifBold18pt7b);
    d.setTextSize(1);
    d.setTextDatum(middle_center);
    for (int n = 1; n <= 12; ++n)
    {
        float a = n * 30.0f * (float)M_PI / 180.0f;
        int x = CLOCK_CX + (int)lroundf(NUM_R * sinf(a));
        int y = CLOCK_CY - (int)lroundf(NUM_R * cosf(a));
        char buf[4];
        snprintf(buf, sizeof(buf), "%d", n);
        d.drawString(buf, x, y);
    }
}

static void drawPlayGlyph(Gfx &d, bool playing, bool connected)
{
    const int gx = CLOCK_CX;
    const int gy = GLYPH_Y;
    d.fillCircle(gx, gy, GLYPH_R, C_CREAM); // clear background patch
    if (!connected)
        return;
    if (playing)
    { // play triangle
        d.fillTriangle(gx - 8, gy - 11, gx - 8, gy + 11, gx + 11, gy, C_RED);
    }
    else
    { // pause bars
        d.fillRect(gx - 9, gy - 11, 6, 22, C_RED);
        d.fillRect(gx + 3, gy - 11, 6, 22, C_RED);
    }
}

static void drawMedallionBase(Gfx &d)
{
    d.fillCircle(CLOCK_CX, CLOCK_CY, HUB_R, C_RED);              // red ring
    d.fillCircle(CLOCK_CX, CLOCK_CY, HUB_R - HUB_RING_W, C_CREAM); // ivory face inside the ring
}

// Render one scrolling text band into the medallion.
static void drawBand(Gfx &d, const String &text, const lgfx::IFont *font, uint16_t color,
                     int y, int &scroll)
{
    if (!bandOk)
        return;
    band.fillSprite(C_CREAM);
    band.setFont(font);
    band.setTextColor(color, C_CREAM);
    int tw = band.textWidth(text.c_str());

    if (tw <= BAND_W)
    {
        band.setTextDatum(middle_center);
        band.drawString(text.c_str(), BAND_W / 2, BAND_H / 2);
        scroll = 0;
    }
    else
    {
        band.setTextDatum(middle_left);
        int x = -scroll;
        band.drawString(text.c_str(), x, BAND_H / 2);
        band.drawString(text.c_str(), x + tw + BAND_GAP, BAND_H / 2); // seamless wrap copy
        if (scroll >= tw + BAND_GAP)
            scroll = 0;
    }
    band.pushSprite(&d, BAND_X, y);
}

static void drawMedallionText(Gfx &d, const CoreState &t)
{
    String title = t.title;
    String artist = t.artist;

    if (!coreLinkOnline())
    {
        title = "";
        artist = "radio offline";
    }
    else if (!t.connected)
    {
        title = "";
        artist = "waiting to pair";
    }
    else if (title.length() == 0 && artist.length() == 0)
    {
        title = "";
        artist = t.playing ? "playing" : "connected";
    }
    if (!clockIsValid())
    {
        artist = "hold to set time";
    }
    if (volOverlayOn())
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "VOL  %d%%", (s_volValue * 100 + VOL_MAX / 2) / VOL_MAX);
        artist = buf;
    }

    drawBand(d, title, &fonts::FreeSerifBold12pt7b, C_INK, TITLE_Y, s_titleScroll);
    drawBand(d, artist, &fonts::FreeSerif12pt7b, C_INK2, ARTIST_Y, s_artistScroll);
}

static void drawClockFull()
{
    int h, m;
    currentHM(h, m);

    Gfx &d = s_frameOk ? static_cast<Gfx &>(s_frame) : static_cast<Gfx &>(*g);
    if (s_frameOk && s_faceOk)
        memcpy(s_frame.getBuffer(), s_face.getBuffer(), s_frame.bufferLength());
    else
        drawDialStatic(d);

    float minAngle = m * 6.0f;
    float hrAngle = ((h % 12) + m / 60.0f) * 30.0f;
    drawHand(d, hrAngle, HR_HAND, HAND_HW_OUTLINE, C_INK);
    drawHand(d, hrAngle, HR_HAND, HAND_HW, C_RED);
    drawHand(d, minAngle, MIN_HAND, HAND_HW, C_RED);

    drawMedallionBase(d);

    const CoreState &t = coreLinkState();
    const bool connected = t.connected && coreLinkOnline();
    drawPlayGlyph(d, t.playing, connected);
    drawMedallionText(d, t);

    const bool overlay = volOverlayOn();
    if (overlay)
        drawVolumeArc(d, s_volValue);

    if (s_frameOk)
        s_frame.pushSprite(g, 0, 0);

    s_arcShownVol = overlay ? s_volValue : -1;
    s_lastMin = m;
    s_lastHour = h;
    s_lastPlaying = t.playing;
    s_lastConnected = connected;
    s_lastTitle = t.title;
    s_lastArtist = t.artist;
    s_lastValid = clockIsValid();
}

// --------------------------------------------------------------- set-time screen ------
//  Laid out to fit entirely inside the round dial (centre CLOCK_CX/CLOCK_CY, radius CLOCK_R).
struct HitBox
{
    int x, y, w, h;
};
static const HitBox HB_H_UP = {CLOCK_CX - 118, CLOCK_CY - 98, 94, 54};
static const HitBox HB_H_DN = {CLOCK_CX - 118, CLOCK_CY + 35, 94, 54};
static const HitBox HB_M_UP = {CLOCK_CX + 24, CLOCK_CY - 98, 94, 54};
static const HitBox HB_M_DN = {CLOCK_CX + 24, CLOCK_CY + 35, 94, 54};
static const HitBox HB_DONE = {CLOCK_CX - 94, CLOCK_CY + 112, 188, 60};

static bool inBox(const HitBox &b, int x, int y)
{
    return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

static void drawArrow(Gfx &d, const HitBox &b, bool up)
{
    int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    if (up)
        d.fillTriangle(cx, cy - 19, cx - 25, cy + 16, cx + 25, cy + 16, C_RED);
    else
        d.fillTriangle(cx, cy + 19, cx - 25, cy - 16, cx + 25, cy - 16, C_RED);
}

static void drawSetTime()
{
    Gfx &d = s_frameOk ? static_cast<Gfx &>(s_frame) : static_cast<Gfx &>(*g);

    // same round backdrop as the clock so it occupies the same area
    drawFaceBase(d);

    d.setTextSize(1);
    d.setTextColor(C_WARMWHITE, C_BLACK);
    d.setFont(&fonts::FreeSerifBold18pt7b);
    d.setTextDatum(middle_center);
    d.drawString("SET TIME", CLOCK_CX, CLOCK_CY - 130);

    drawArrow(d, HB_H_UP, true);
    drawArrow(d, HB_H_DN, false);
    drawArrow(d, HB_M_UP, true);
    drawArrow(d, HB_M_DN, false);

    d.setFont(&fonts::FreeSerifBold24pt7b);
    d.setTextSize(1.5f);
    d.setTextColor(C_WARMWHITE, C_BLACK);
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d", s_setH);
    d.drawString(buf, CLOCK_CX - 71, CLOCK_CY);
    d.drawString(":", CLOCK_CX, CLOCK_CY - 6);
    snprintf(buf, sizeof(buf), "%02d", s_setM);
    d.drawString(buf, CLOCK_CX + 71, CLOCK_CY);
    d.setTextSize(1);

    d.fillRoundRect(HB_DONE.x, HB_DONE.y, HB_DONE.w, HB_DONE.h, 12, C_RED);
    d.setFont(&fonts::FreeSerifBold18pt7b);
    d.setTextColor(C_WARMWHITE, C_RED);
    d.drawString("DONE", HB_DONE.x + HB_DONE.w / 2, HB_DONE.y + HB_DONE.h / 2);

    if (s_frameOk)
        s_frame.pushSprite(g, 0, 0);
    s_setDirty = false;
}

static void handleSetTimeTouch(int x, int y)
{
    if (inBox(HB_H_UP, x, y))
        uiSetTimeAdjustHour(+1);
    else if (inBox(HB_H_DN, x, y))
        uiSetTimeAdjustHour(-1);
    else if (inBox(HB_M_UP, x, y))
        uiSetTimeAdjustMinute(+1);
    else if (inBox(HB_M_DN, x, y))
        uiSetTimeAdjustMinute(-1);
    else if (inBox(HB_DONE, x, y))
        uiSetTimeConfirm();
}

// ------------------------------------------------------------------ touch -------------
//  MODE_CLOCK   : short tap toggles play/pause (sent to the core); tap-and-hold opens set-time.
//  MODE_SET_TIME: taps act on the on-screen arrows / DONE button immediately.
static void pollTouch()
{
    int32_t tx = 0, ty = 0;
    bool touched = touchGet(tx, ty);
    uint32_t now = millis();

    if (g_mode == MODE_SET_TIME)
    {
        bool edge = touched && !s_wasTouched; // rising edge only
        s_wasTouched = touched;
        if (edge)
            handleSetTimeTouch(tx, ty);
        return;
    }

    // MODE_CLOCK
    if (touched && !s_wasTouched)
    {
        // press begins
        s_touchStart = now;
        s_longFired = false;
    }
    else if (touched && s_wasTouched)
    {
        // held: open set-time once the hold threshold is reached
        if (!s_longFired && (now - s_touchStart) >= BTN_LONGPRESS_MS)
        {
            s_longFired = true;
            uiEnterSetTime();
        }
    }
    else if (!touched && s_wasTouched)
    {
        // released: a short tap toggles play/pause
        if (!s_longFired && (now - s_touchStart) < BTN_LONGPRESS_MS)
            coreLinkSendCmd(LINK_CMD_PLAY_PAUSE);
    }
    s_wasTouched = touched;
}

// ------------------------------------------------------------------ public ------------
void uiBegin(LGFX *gfx)
{
    // If this boot is a wake from standby, the backlight pin was latched LOW and held across
    // deep sleep. Release that hold before init so the panel/LEDC can drive it again.
    gpio_hold_dis((gpio_num_t)PIN_LCD_BL);
    gpio_deep_sleep_hold_dis();

    g = gfx;
    g->init();
    g->setBrightness(0); // keep dark until the first full frame is in the frame buffer
    g->setRotation(0);

    s_face.setPsram(true);
    s_face.setColorDepth(16);
    s_faceOk = s_face.createSprite(SCREEN_W, SCREEN_H) != nullptr;
    s_frame.setPsram(true);
    s_frame.setColorDepth(16);
    s_frameOk = s_frame.createSprite(SCREEN_W, SCREEN_H) != nullptr;
    if (s_faceOk)
        drawDialStatic(s_face);

    band.setColorDepth(16);
    bandOk = band.createSprite(BAND_W, BAND_H) != nullptr;

    Serial.printf("[UI] panel %dx%d, face sprite %s, frame sprite %s, band %s, PSRAM free %u\n",
                  (int)g->width(), (int)g->height(), s_faceOk ? "ok" : "FAILED",
                  s_frameOk ? "ok" : "FAILED", bandOk ? "ok" : "FAILED",
                  (unsigned)ESP.getFreePsram());

    g_mode = MODE_CLOCK;
    uiForceRedraw();
    g->setBrightness(BACKLIGHT_LEVEL);
}

void uiForceRedraw()
{
    if (!g)
        return;
    if (g_mode == MODE_SET_TIME)
    {
        s_setDirty = true;
        drawSetTime();
    }
    else
    {
        drawClockFull();
    }
}

void uiPrepareForSleep()
{
    // Blank + sleep the panel so a still-powered display can't show a lit grey raster.
    if (g)
    {
        g->fillScreen(C_BLACK);
        g->setBrightness(0);
        g->panelSleep(); // ST7701: display off + sleep in
    }

    // The backlight (PIN_LCD_BL) is driven by LEDC PWM. During deep sleep the LEDC stops and
    // the pad would float. Reclaim the pin as a plain output driven LOW and latch it so it
    // stays off in deep sleep.
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, LOW); // active-high backlight -> LOW = off
    gpio_hold_en((gpio_num_t)PIN_LCD_BL);
    gpio_deep_sleep_hold_en();
}

void uiNotifyVolume(uint8_t volume)
{
    s_volValue = volume;
    s_volOverlayUntil = millis() + VOL_OVERLAY_MS;
}

void uiHandleInput(uint8_t src, uint8_t kind, int8_t delta)
{
    if (g_mode == MODE_SET_TIME)
    {
        if (kind == LINK_KIND_ROTATE && src == LINK_SRC_TRK)
            uiSetTimeAdjustHour(delta);
        else if (kind == LINK_KIND_ROTATE && src == LINK_SRC_VOL)
            uiSetTimeAdjustMinute(delta);
        else if (kind == LINK_KIND_SHORT && src == LINK_SRC_TRK)
            uiSetTimeConfirm();
        else if (kind == LINK_KIND_SHORT && src == LINK_SRC_VOL)
            uiSetTimeCancel();
    }
    else if (kind == LINK_KIND_LONG && src == LINK_SRC_TRK)
    {
        uiEnterSetTime();
    }
}

void uiTick()
{
    if (!g)
        return;
    pollTouch();

    if (g_mode == MODE_SET_TIME)
    {
        if (s_setDirty)
            drawSetTime();
        return;
    }

    const uint32_t now = millis();
    const CoreState &t = coreLinkState();
    const bool connected = t.connected && coreLinkOnline();

    // minute / hand change -> full dial redraw
    int h, m;
    currentHM(h, m);
    bool validChanged = (clockIsValid() != s_lastValid);
    if (m != s_lastMin || h != s_lastHour || validChanged)
    {
        drawClockFull();
    }

    // play / connection state change -> refresh glyph
    if (t.playing != s_lastPlaying || connected != s_lastConnected)
    {
        drawPlayGlyph(*g, t.playing, connected);
        s_lastPlaying = t.playing;
        s_lastConnected = connected;
    }

    // track text change -> reset scroll
    if (t.title != s_lastTitle || t.artist != s_lastArtist)
    {
        s_titleScroll = 0;
        s_artistScroll = 0;
        s_lastTitle = t.title;
        s_lastArtist = t.artist;
        drawMedallionText(*g, t);
    }

    // scrolling animation (~33 fps)
    if (now - s_lastScrollMs >= 30)
    {
        s_lastScrollMs = now;
        s_titleScroll += 1;
        s_artistScroll += 1;
        drawMedallionText(*g, t);
    }

    // volume gauge on the bezel: draw while active, restore the plain bezel after
    if (volOverlayOn())
    {
        if (s_arcShownVol != s_volValue)
        {
            drawVolumeArc(*g, s_volValue);
            s_arcShownVol = s_volValue;
        }
    }
    else if (s_arcShownVol >= 0)
    {
        restoreBezel(*g);
        s_arcShownVol = -1;
    }
}

// --- set-time control entry points ----------------------------------------------------
void uiEnterSetTime()
{
    currentHM(s_setH, s_setM);
    setMode(MODE_SET_TIME);
    s_setDirty = true;
    drawSetTime();
}

void uiSetTimeAdjustHour(int delta)
{
    s_setH = ((s_setH + delta) % 24 + 24) % 24;
    s_setDirty = true;
}

void uiSetTimeAdjustMinute(int delta)
{
    s_setM = ((s_setM + delta) % 60 + 60) % 60;
    s_setDirty = true;
}

void uiSetTimeConfirm()
{
    clockSet(s_setH, s_setM);
    setMode(MODE_CLOCK);
    s_lastMin = -1;
    s_lastHour = -1; // force a redraw
    uiForceRedraw();
}

void uiSetTimeCancel()
{
    setMode(MODE_CLOCK);
    s_lastMin = -1;
    s_lastHour = -1;
    uiForceRedraw();
}
