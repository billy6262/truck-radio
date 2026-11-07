// =====================================================================================
//  Display UI implementation.
//
//  Layout (portrait 320x480):
//    - Dark frame fills the panel.
//    - Round ivory dial (radius CLOCK_R) with vintage serif numerals and minute ticks.
//    - Red hour + minute hands (no second hand) sweep to the rim; their hubs are hidden
//      under a central ivory medallion.
//    - The medallion shows the current track title (line 1) and artist (line 2),
//      horizontally scrolling when too long.
//    - A small play/pause glyph sits near the top of the dial; a transient "VOL nn"
//      overlay appears below the dial when the volume knob moves.
//
//  The full dial is only redrawn on a minute change (there is no second hand), which
//  keeps rendering cheap. Track text updates redraw just the two small medallion bands
//  via a reusable sprite, so scrolling stays smooth and never disturbs the hands.
// =====================================================================================
#include "display_ui.h"
#include "LGFX_Config.h"
#include "config.h"
#include "app_mode.h"
#include "track_state.h"
#include "clock_time.h"
#include "audio_bt.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <math.h>

// ---- Global UI mode ------------------------------------------------------------------
volatile AppMode g_mode = MODE_CLOCK;

// ---- Colour palette (1957/59 Ford F100 radio) ----------------------------------------
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
static constexpr uint16_t C_CREAM = RGB565(0xEC, 0xE1, 0xC4);     // dial face
static constexpr uint16_t C_INK = RGB565(0x34, 0x27, 0x18);       // numerals / text
static constexpr uint16_t C_INK2 = RGB565(0x6A, 0x57, 0x3C);      // secondary text
static constexpr uint16_t C_RED = RGB565(0xC2, 0x1A, 0x12);       // hands / accents
static constexpr uint16_t C_GOLD = RGB565(0xA9, 0x86, 0x3A);      // trim ring
static constexpr uint16_t C_FRAME = RGB565(0x12, 0x0E, 0x0A);     // outer frame
static constexpr uint16_t C_BLACK = RGB565(0x00, 0x00, 0x00);     // medallion outer ring
static constexpr uint16_t C_WARMWHITE = RGB565(0xFA, 0xF0, 0xDC); // numerals / hash marks

// ---- Geometry ------------------------------------------------------------------------
static constexpr int HUB_R = 76;              // central medallion radius (red ring position)
static constexpr int NUM_R = 122;             // numeral ring radius
static constexpr int MIN_HAND = 112;          // minute hand length
static constexpr int HR_HAND = 100;           // hour hand length (lengthened)
static constexpr int BAND_W = 132;            // medallion text band width
static constexpr int BAND_H = 26;             // medallion text band height
static constexpr int BAND_GAP = 28;           // gap between scrolled copies
static constexpr int TITLE_Y = CLOCK_CY - 22; // top-left Y of title band
static constexpr int ARTIST_Y = CLOCK_CY + 6; // top-left Y of artist band
static constexpr int BAND_X = CLOCK_CX - BAND_W / 2;

// ---- State ---------------------------------------------------------------------------
static LGFX *g = nullptr;
static lgfx::LGFX_Sprite band(nullptr);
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

// time-set working values
static int s_setH = 12;
static int s_setM = 0;
static bool s_setDirty = true;
static bool s_wasTouched = false;
static uint32_t s_touchStart = 0; // press start for tap vs tap-and-hold
static bool s_longFired = false;  // set-time already opened for this touch

// ------------------------------------------------------------------ helpers -----------
static void handEndpoint(float angleDeg, int len, int &x, int &y)
{
    float a = angleDeg * (float)M_PI / 180.0f;
    x = CLOCK_CX + (int)lroundf(len * sinf(a));
    y = CLOCK_CY - (int)lroundf(len * cosf(a));
}

// Draw a tapered hand from the centre outwards; the base is hidden by the medallion.
static void drawHand(float angleDeg, int len, int halfWidth, uint16_t color)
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
    g->fillTriangle(b1x, b1y, b2x, b2y, tipX, tipY, color);
}

static void drawDialStatic()
{
    g->fillScreen(C_FRAME);

    // gold outer bezel, then a solid black face all the way in to the medallion
    g->fillCircle(CLOCK_CX, CLOCK_CY, CLOCK_R, C_GOLD);
    g->fillCircle(CLOCK_CX, CLOCK_CY, CLOCK_R - 4, C_BLACK);

    // minute ticks
    for (int i = 0; i < 60; ++i)
    {
        float a = i * 6.0f * (float)M_PI / 180.0f;
        bool major = (i % 5) == 0;
        int rOut = CLOCK_R - 12;
        int rIn = major ? CLOCK_R - 26 : CLOCK_R - 18;
        int x0 = CLOCK_CX + (int)lroundf(rIn * sinf(a));
        int y0 = CLOCK_CY - (int)lroundf(rIn * cosf(a));
        int x1 = CLOCK_CX + (int)lroundf(rOut * sinf(a));
        int y1 = CLOCK_CY - (int)lroundf(rOut * cosf(a));
        if (major)
        {
            g->drawWideLine(x0, y0, x1, y1, 3, C_WARMWHITE);
        }
        else
        {
            g->drawLine(x0, y0, x1, y1, C_WARMWHITE);
        }
    }

    // vintage serif numerals 1..12
    g->setTextColor(C_WARMWHITE, C_BLACK);
    g->setFont(&fonts::FreeSerifBold12pt7b);
    g->setTextDatum(middle_center);
    for (int n = 1; n <= 12; ++n)
    {
        float a = n * 30.0f * (float)M_PI / 180.0f;
        int x = CLOCK_CX + (int)lroundf(NUM_R * sinf(a));
        int y = CLOCK_CY - (int)lroundf(NUM_R * cosf(a));
        char buf[4];
        snprintf(buf, sizeof(buf), "%d", n);
        g->drawString(buf, x, y);
    }
}

static void drawPlayGlyph(bool playing, bool connected)
{
    const int gx = CLOCK_CX;
    const int gy = CLOCK_CY - 45;       // inside the medallion, above the text bands
    g->fillCircle(gx, gy, 12, C_CREAM); // clear background patch
    if (!connected)
        return;
    if (playing)
    { // play triangle
        g->fillTriangle(gx - 5, gy - 7, gx - 5, gy + 7, gx + 7, gy, C_RED);
    }
    else
    { // pause bars
        g->fillRect(gx - 6, gy - 7, 4, 14, C_RED);
        g->fillRect(gx + 2, gy - 7, 4, 14, C_RED);
    }
}

static void drawMedallionBase()
{
    g->fillCircle(CLOCK_CX, CLOCK_CY, HUB_R, C_RED);       // red ring
    g->fillCircle(CLOCK_CX, CLOCK_CY, HUB_R - 3, C_CREAM); // ivory face inside the ring
}

// Render one scrolling text band into the medallion.
static void drawBand(const String &text, const lgfx::IFont *font, uint16_t color,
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
    band.pushSprite(g, BAND_X, y);
}

static void drawMedallionText(const TrackInfo &t)
{
    String title = t.title;
    String artist = t.artist;

    if (!t.connected)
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
        artist = "tap centre to set time";
    }

    drawBand(title, &fonts::FreeSerifBold9pt7b, C_INK, TITLE_Y, s_titleScroll);
    drawBand(artist, &fonts::FreeSerif9pt7b, C_INK2, ARTIST_Y, s_artistScroll);
}

static void drawClockFull()
{
    int h, m;
    if (clockIsValid())
        clockGetHM(h, m);
    else
    {
        h = 12;
        m = 0;
    }

    drawDialStatic();

    float minAngle = m * 6.0f;
    float hrAngle = ((h % 12) + m / 60.0f) * 30.0f;
    drawHand(hrAngle, HR_HAND, 18, C_INK);   // 3x width
    drawHand(hrAngle, HR_HAND, 12, C_RED);   // 3x width
    drawHand(minAngle, MIN_HAND, 12, C_RED); // 3x width

    drawMedallionBase();

    TrackInfo t = trackGetCopy();
    drawPlayGlyph(t.playing, t.connected);
    drawMedallionText(t);

    s_lastMin = m;
    s_lastHour = h;
    s_lastPlaying = t.playing;
    s_lastConnected = t.connected;
    s_lastTitle = t.title;
    s_lastArtist = t.artist;
    s_lastValid = clockIsValid();
}

// --------------------------------------------------------------- volume overlay -------
static void drawVolumeOverlay()
{
    const int y = CLOCK_CY + CLOCK_R + 24;
    g->setFont(&fonts::FreeSansBold12pt7b);
    g->setTextDatum(middle_center);
    if (millis() < s_volOverlayUntil)
    {
        int pct = (s_volValue * 100 + VOL_MAX / 2) / VOL_MAX;
        char buf[16];
        snprintf(buf, sizeof(buf), "VOL  %d%%", pct);
        g->setTextColor(C_CREAM, C_FRAME);
        g->drawString(buf, CLOCK_CX, y);
        // simple bar
        int barW = 200, barX = CLOCK_CX - barW / 2, barY = y + 18;
        g->drawRect(barX, barY, barW, 8, C_CREAM);
        g->fillRect(barX + 1, barY + 1, (barW - 2) * s_volValue / VOL_MAX, 6, C_RED);
    }
    else
    {
        g->fillRect(0, y - 14, SCREEN_W, 44, C_FRAME); // erase overlay area
    }
}

// --------------------------------------------------------------- set-time screen ------
//  Laid out to fit entirely inside the round clock area (centre CLOCK_CX/CLOCK_CY, radius CLOCK_R).
struct HitBox
{
    int x, y, w, h;
};
static const HitBox HB_H_UP = {85, 178, 60, 34};
static const HitBox HB_H_DN = {85, 262, 60, 34};
static const HitBox HB_M_UP = {175, 178, 60, 34};
static const HitBox HB_M_DN = {175, 262, 60, 34};
static const HitBox HB_DONE = {100, 318, 120, 40};

static bool inBox(const HitBox &b, int x, int y)
{
    return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

static void drawArrow(const HitBox &b, bool up)
{
    int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    if (up)
        g->fillTriangle(cx, cy - 12, cx - 16, cy + 10, cx + 16, cy + 10, C_RED);
    else
        g->fillTriangle(cx, cy + 12, cx - 16, cy - 10, cx + 16, cy - 10, C_RED);
}

static void drawSetTime()
{
    // same round backdrop as the clock so it occupies the same area
    g->fillScreen(C_FRAME);
    g->fillCircle(CLOCK_CX, CLOCK_CY, CLOCK_R, C_GOLD);
    g->fillCircle(CLOCK_CX, CLOCK_CY, CLOCK_R - 4, C_BLACK);

    g->setTextColor(C_WARMWHITE, C_BLACK);
    g->setFont(&fonts::FreeSerifBold12pt7b);
    g->setTextDatum(middle_center);
    g->drawString("SET TIME", CLOCK_CX, 158);

    drawArrow(HB_H_UP, true);
    drawArrow(HB_H_DN, false);
    drawArrow(HB_M_UP, true);
    drawArrow(HB_M_DN, false);

    g->setFont(&fonts::FreeSerifBold24pt7b);
    g->setTextColor(C_WARMWHITE, C_BLACK);
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d", s_setH);
    g->drawString(buf, 115, 240);
    g->drawString(":", CLOCK_CX, 236);
    snprintf(buf, sizeof(buf), "%02d", s_setM);
    g->drawString(buf, 205, 240);

    g->fillRoundRect(HB_DONE.x, HB_DONE.y, HB_DONE.w, HB_DONE.h, 8, C_RED);
    g->setFont(&fonts::FreeSerifBold12pt7b);
    g->setTextColor(C_WARMWHITE, C_RED);
    g->drawString("DONE", HB_DONE.x + HB_DONE.w / 2, HB_DONE.y + HB_DONE.h / 2);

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
//  MODE_CLOCK : short tap toggles play/pause; tap-and-hold opens the set-time screen.
//  MODE_SET_TIME: taps act on the on-screen arrows / DONE button immediately.
static void pollTouch()
{
    int32_t tx, ty;
    bool touched = g->getTouch(&tx, &ty);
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
            audioBtTogglePlayPause();
    }
    s_wasTouched = touched;
}

// ------------------------------------------------------------------ public ------------
void uiBegin(LGFX *gfx)
{
    // If this boot is a wake from standby, the backlight pin was latched LOW and held across
    // deep sleep. Release that hold before init so the panel/LEDC can drive it again.
    gpio_hold_dis((gpio_num_t)PIN_LCD_BL);

    g = gfx;
    g->init();
    g->setRotation(0);
    g->setBrightness(255);

    band.setColorDepth(16);
    bandOk = band.createSprite(BAND_W, BAND_H);

    g_mode = MODE_CLOCK;
    uiForceRedraw();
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
        drawVolumeOverlay();
    }
}

void uiSetBacklight(bool on)
{
    if (g)
        g->setBrightness(on ? 255 : 0);
}

void uiPrepareForSleep()
{
    // Blank + sleep the panel so a still-powered display can't show a lit grey raster.
    if (g)
    {
        g->fillScreen(C_BLACK);
        g->setBrightness(0);
        g->sleep(); // ST7796S: display off + sleep in
    }

    // The backlight (PIN_LCD_BL) is driven by LEDC PWM. During deep sleep the LEDC stops and
    // the pad floats, which lets many backlight circuits switch back ON -> the grey screen.
    // Reclaim the pin as a plain output driven LOW and latch it so it stays off in deep sleep.
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, LOW); // active-high backlight -> LOW = off
    gpio_hold_en((gpio_num_t)PIN_LCD_BL);
    gpio_deep_sleep_hold_en();
}

void uiNotifyVolume(uint8_t volume)
{
    s_volValue = volume;
    s_volOverlayUntil = millis() + 1500;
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

    uint32_t now = millis();
    TrackInfo t = trackGetCopy();

    // minute / hand change -> full dial redraw
    int h, m;
    if (clockIsValid())
        clockGetHM(h, m);
    else
    {
        h = 12;
        m = 0;
    }
    bool validChanged = (clockIsValid() != s_lastValid);
    if (m != s_lastMin || h != s_lastHour || validChanged)
    {
        drawClockFull();
    }

    // play / connection state change -> refresh glyph + medallion
    if (t.playing != s_lastPlaying || t.connected != s_lastConnected)
    {
        drawPlayGlyph(t.playing, t.connected);
        s_lastPlaying = t.playing;
        s_lastConnected = t.connected;
    }

    // track text change -> reset scroll
    if (t.title != s_lastTitle || t.artist != s_lastArtist)
    {
        s_titleScroll = 0;
        s_artistScroll = 0;
        s_lastTitle = t.title;
        s_lastArtist = t.artist;
        drawMedallionText(t);
    }

    // scrolling animation (~33 fps)
    if (now - s_lastScrollMs >= 30)
    {
        s_lastScrollMs = now;
        s_titleScroll += 1;
        s_artistScroll += 1;
        drawMedallionText(t);
    }

    // volume overlay lifetime
    static bool overlayWasOn = false;
    bool overlayOn = now < s_volOverlayUntil;
    if (overlayOn || overlayWasOn)
    {
        drawVolumeOverlay();
        overlayWasOn = overlayOn;
    }
}

// --- set-time control entry points ----------------------------------------------------
void uiEnterSetTime()
{
    if (clockIsValid())
        clockGetHM(s_setH, s_setM);
    else
    {
        s_setH = 12;
        s_setM = 0;
    }
    g_mode = MODE_SET_TIME;
    s_setDirty = true;
    drawSetTime();
}

void uiSetTimeAdjustHour(int delta)
{
    s_setH = (s_setH + delta + 24) % 24;
    s_setDirty = true;
}

void uiSetTimeAdjustMinute(int delta)
{
    s_setM = (s_setM + delta + 60) % 60;
    s_setDirty = true;
}

void uiSetTimeConfirm()
{
    clockSet(s_setH, s_setM);
    g_mode = MODE_CLOCK;
    s_lastMin = -1;
    s_lastHour = -1; // force a redraw
    uiForceRedraw();
}

void uiSetTimeCancel()
{
    g_mode = MODE_CLOCK;
    s_lastMin = -1;
    s_lastHour = -1;
    uiForceRedraw();
}
