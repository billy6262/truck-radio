// =====================================================================================
//  Display UI implementation (480x480 round panel) -- vintage Ford F100 clock face.
//
//  Look (same style cues as before, re-rendered with anti-aliasing and depth):
//    - Black dial (warm charcoal centre falling off to the rim, faint glass sheen) inside a
//      polished brass bezel lit from the upper left, with a dark recess between them.
//    - Warm-white railroad minute track: 60 ticks, heavier every 5 min and at the quarters.
//    - Vintage serif numerals 1..12 (DejaVu Serif Bold, anti-aliased).
//    - Red hour + minute hands, faceted (lit / shaded halves), no second hand; the hour hand
//      keeps its dark ink outline. Their hubs hide under the central cream medallion with
//      its red ring.
//    - Medallion: play/pause glyph, track title (serif bold) over artist (serif) with a
//      brass rule and red diamond between them; long text scrolls with soft edges.
//    - Volume: a 270-degree red gauge lights over the bezel with a warm-white needle, and
//      "VOL nn%" (red) replaces the artist line.
//    - Set-time screen in the same palette: cream plate with ink digits, faceted red arrows,
//      red DONE button with brass trim.
//
//  Rendering
//    s_face  (PSRAM sprite): the static dial, rendered once per boot by a per-pixel shader
//            (exact anti-aliasing, ordered dithering so dark gradients don't band in RGB565).
//    s_frame (PSRAM sprite): the compose buffer. It ALWAYS mirrors the screen: every change
//            is drawn into it first, then pushed (whole frame, or just a text band).
//    Bands  : two small RAM sprites for the scrolling title/artist, each with its own
//            anti-aliased font loaded, drawn over a cached copy of the medallion behind them.
// =====================================================================================
#include "display_ui.h"
#include "LGFX_Config.h"
#include "config.h"
#include "app_mode.h"
#include "link_protocol.h"
#include "core_link.h"
#include "rtc_clock.h"
#include "touch_gt911.h"
#include "ui_fonts.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <algorithm>

static_assert((int)MODE_CLOCK == (int)LINK_MODE_CLOCK && (int)MODE_SET_TIME == (int)LINK_MODE_SET_TIME,
              "AppMode values must match LINK_MODE_*");

// ---- Global UI mode ------------------------------------------------------------------
volatile AppMode g_mode = MODE_CLOCK;

// ---- Colour palette (1957/59 Ford F100 radio) ----------------------------------------
//  RGB565 constants for LovyanGFX calls...
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
static constexpr uint16_t C_CREAM = RGB565(0xEC, 0xE1, 0xC4);     // medallion / plate face
static constexpr uint16_t C_INK = RGB565(0x34, 0x27, 0x18);       // text / hand outline
static constexpr uint16_t C_INK2 = RGB565(0x6A, 0x57, 0x3C);      // secondary text
static constexpr uint16_t C_RED = RGB565(0xC2, 0x1A, 0x12);       // hands / accents
static constexpr uint16_t C_GOLD = RGB565(0xA9, 0x86, 0x3A);      // brass trim
static constexpr uint16_t C_WARMWHITE = RGB565(0xFA, 0xF0, 0xDC); // numerals / ticks
static constexpr uint16_t C_BLACK = 0x0000;

//  ...and float colours for the per-pixel shaders.
struct Col
{
    float r, g, b;
};
static constexpr Col K_FRAME = {18, 14, 10};       // outside the bezel (hidden by the glass)
static constexpr Col K_FACE_C = {36, 31, 25};      // dial centre: warm charcoal
static constexpr Col K_FACE_E = {5, 4, 3};         // dial rim
static constexpr Col K_LIP = {7, 5, 3};            // recess between dial and bezel
static constexpr Col K_TRACK = {182, 172, 152};    // railroad rings
static constexpr Col K_TICK_MINOR = {218, 208, 188};
static constexpr Col K_WARMWHITE = {250, 240, 220};
static constexpr Col K_GOLD_D = {58, 42, 14}, K_GOLD_M = {169, 134, 58}, K_GOLD_L = {252, 236, 176};
static constexpr Col K_RED_D = {104, 10, 6}, K_RED_M = {194, 26, 18}, K_RED_L = {246, 112, 92};
static constexpr Col K_GAUGE_D = {14, 10, 6}, K_GAUGE_M = {52, 39, 24}, K_GAUGE_L = {112, 90, 62};
static constexpr Col K_RED_LIT = {222, 48, 34}, K_RED_SHADE = {148, 16, 10};
static constexpr Col K_INK = {52, 39, 24};
static constexpr Col K_CREAM_C = {248, 241, 224}, K_CREAM_E = {228, 216, 186};
static constexpr Col K_RULE = {150, 118, 52};

// ---- Geometry ------------------------------------------------------------------------
static constexpr float FCX = CLOCK_CX, FCY = CLOCK_CY;
static constexpr float R_BEZ_OUT = CLOCK_R + 0.5f;    // brass bezel outer edge
static constexpr float R_BEZ_IN = CLOCK_R - 11.5f;    // ...inner edge (12 px ring)
static constexpr float R_LIP = CLOCK_R - 15.0f;       // dark recess, dial starts inside
static constexpr float R_TRACK_OUT = 213.5f;          // railroad minute track, outer ring
static constexpr float R_TRACK_IN = 204.5f;           // ...inner ring (minor ticks between)
static constexpr float R_TICK_MAJ_IN = 194.0f;        // 5-minute ticks reach in to here
static constexpr float R_TICK_Q_IN = 189.0f;          // quarter-hour ticks reach in to here
static constexpr int NUM_R = 166;                     // numeral centre radius
static constexpr int HUB_R = 120;                     // medallion: red ring outer edge
static constexpr float R_RING_IN = HUB_R - 8.5f;      // red ring inner edge
static constexpr float R_CREAM = HUB_R - 10.0f;       // cream face (brass pinstripe between)
//  Hands taper from just under the medallion edge (H_BASE), so the visible part has body.
static constexpr float H_BASE = 96.0f;
static constexpr float MIN_LEN = 209, MIN_HW = 10.0f, MIN_INK_HW = 11.5f, MIN_INK_LEN = MIN_LEN + 3;
static constexpr float HR_LEN = 158, HR_HW = 12.5f, HR_INK_HW = 16.8f, HR_INK_LEN = HR_LEN + 5;
static constexpr int GLYPH_Y = CLOCK_CY - 76;         // play/pause glyph centre
static constexpr int BAND_W = 196;                    // medallion text band
static constexpr int BAND_H = 36;
static constexpr int BAND_X = CLOCK_CX - BAND_W / 2;
static constexpr int TITLE_Y = CLOCK_CY - 44;
static constexpr int ARTIST_Y = CLOCK_CY + 8;
static constexpr int CENTER_Y = CLOCK_CY - BAND_H / 2; // single-line mode (no title)
static constexpr int BAND_GAP = 44;                   // gap between scrolled copies
static constexpr int BAND_FADE = 14;                  // soft fade at the band ends
//  Volume gauge over the bezel: 270 degrees clockwise from 7:30 to 4:30
//  (angles: 0 = 3 o'clock, increasing clockwise).
static constexpr float VOL_ARC_START = 135.0f;
static constexpr float VOL_ARC_SWEEP = 270.0f;
//  Light direction (screen x right, y down, z toward the viewer): from the upper left.
static constexpr float LX = -0.55f, LY = -0.65f, LZ = 0.52f;

// ---- State ---------------------------------------------------------------------------
static LGFX *g = nullptr;
static lgfx::LGFX_Sprite s_face;  // static dial, PSRAM
static lgfx::LGFX_Sprite s_frame; // compose buffer = what is on screen, PSRAM
static uint16_t *s_faceBuf = nullptr;
static uint16_t *s_frameBuf = nullptr;
static bool s_ready = false;
static bool s_swap = true; // sprite stores RGB565 byte-swapped (detected at boot)

struct Band
{
    lgfx::LGFX_Sprite spr;
    uint16_t *bg = nullptr; // medallion pixels behind the band
    int y = 0;
    int scroll = 0;
    int textW = 0;
    uint16_t color = C_INK;
    String text;
};
static Band s_title, s_artist; // two-line mode: title / rule / artist
static Band s_center;          // single-line mode (no title): status or artist, centred
static bool s_singleLine = false;
static bool s_bandBgOk = false;
static uint32_t s_lastScrollMs = 0;

static int s_lastMin = -1;
static int s_lastHour = -1;
static bool s_lastPlaying = false;
static bool s_lastConnected = false;
static bool s_lastValid = true;

static uint32_t s_volOverlayUntil = 0;
static uint8_t s_volValue = 0;
static int s_arcShownVol = -1; // volume drawn on the bezel, -1 = plain bezel

// time-set working values
static int s_setH = 12;
static int s_setM = 0;
static bool s_setDirty = true;
static bool s_wasTouched = false;
static uint32_t s_touchStart = 0; // press start for tap vs tap-and-hold
static bool s_longFired = false;  // set-time already opened for this touch

#if UI_DEBUG_COMMANDS
static bool s_demo = false;   // fake state for previews / screenshots
static int s_demoConn = 0;    // 0 = connected, 1 = waiting to pair, 2 = radio offline
static bool s_demoLong = false;
static CoreState s_demoState;
#endif

// ------------------------------------------------------------------ state access ------
static const CoreState &uiState()
{
#if UI_DEBUG_COMMANDS
    if (s_demo)
        return s_demoState;
#endif
    return coreLinkState();
}
static bool uiOnline()
{
#if UI_DEBUG_COMMANDS
    if (s_demo)
        return s_demoConn != 2;
#endif
    return coreLinkOnline();
}
static bool uiClockValid()
{
#if UI_DEBUG_COMMANDS
    if (s_demo)
        return true;
#endif
    return clockIsValid();
}
static void currentHM(int &h, int &m)
{
#if UI_DEBUG_COMMANDS
    if (s_demo)
    {
        h = 10;
        m = 8;
        return;
    }
#endif
    if (clockIsValid())
        clockGetHM(h, m);
    else
    {
        h = 12;
        m = 0;
    }
}

static bool volOverlayOn() { return (int32_t)(s_volOverlayUntil - millis()) > 0; }

static void setMode(AppMode m)
{
    g_mode = m;
    coreLinkSendMode((uint8_t)m);
}

// ------------------------------------------------------------------ pixel maths -------
static inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static inline float smooth01(float e0, float e1, float x)
{
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
static inline Col mix(const Col &a, const Col &b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
static inline Col scale(const Col &a, float k) { return {a.r * k, a.g * k, a.b * k}; }

static const uint8_t BAYER4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static inline uint16_t toRaw(uint16_t v) { return s_swap ? (uint16_t)((v >> 8) | (v << 8)) : v; }
static inline uint16_t fromRaw(uint16_t raw) { return s_swap ? (uint16_t)((raw >> 8) | (raw << 8)) : raw; }

// Float colour -> sprite pixel, with 4x4 ordered dithering (no banding in dark gradients).
static inline uint16_t pack(const Col &c, int x, int y)
{
    const float t = (BAYER4[y & 3][x & 3] + 0.5f) * (1.0f / 16.0f);
    int r = (int)(c.r * (31.0f / 255.0f) + t);
    int gg = (int)(c.g * (63.0f / 255.0f) + t);
    int b = (int)(c.b * (31.0f / 255.0f) + t);
    r = r < 0 ? 0 : (r > 31 ? 31 : r);
    gg = gg < 0 ? 0 : (gg > 63 ? 63 : gg);
    b = b < 0 ? 0 : (b > 31 ? 31 : b);
    return toRaw((uint16_t)((r << 11) | (gg << 5) | b));
}
static inline Col unpack(uint16_t raw)
{
    const uint16_t v = fromRaw(raw);
    return {(float)((v >> 11) & 31) * (255.0f / 31.0f), (float)((v >> 5) & 63) * (255.0f / 63.0f),
            (float)(v & 31) * (255.0f / 31.0f)};
}

// Brightness 0..1 of a convex, rounded ring (bezel / medallion ring / gauge) at radial
// position p (0 = inner edge, 1 = outer edge) in direction (ux, uy) from the centre, lit
// from the upper left: highlights on the lower-right inner slope and upper-left outer slope.
static float ringShade(float p, float ux, float uy)
{
    const float s = cosf(p * (float)M_PI) * 0.95f;
    const float nx = -s * ux, ny = -s * uy;
    float diff = (nx * LX + ny * LY + LZ) / sqrtf(nx * nx + ny * ny + 1.0f);
    if (diff < 0.0f)
        diff = 0.0f;
    const float d2 = diff * diff, d4 = d2 * d2, d8 = d4 * d4;
    const float v = 0.30f + 0.62f * diff + 0.40f * d8 * d4; // ambient + diffuse + specular
    return v > 1.0f ? 1.0f : v;
}
static inline Col ramp3(float s, const Col &dk, const Col &md, const Col &lt)
{
    return s < 0.55f ? mix(dk, md, s / 0.55f) : mix(md, lt, (s - 0.55f) / 0.45f);
}

// ------------------------------------------------------------------ primitives --------
struct Pt
{
    float x, y;
};

// Anti-aliased convex polygon (n <= 6), blended onto a sprite buffer. grow > 0 dilates it.
static void fillPolyAA(uint16_t *buf, const Pt *p, int n, const Col &col, float grow = 0.0f)
{
    float nx[6], ny[6], nc[6];
    float area = 0.0f, minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (int i = 0; i < n; ++i)
    {
        const Pt &a = p[i], &b = p[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
        minx = fminf(minx, a.x);
        maxx = fmaxf(maxx, a.x);
        miny = fminf(miny, a.y);
        maxy = fmaxf(maxy, a.y);
    }
    const float sgn = area >= 0.0f ? 1.0f : -1.0f;
    for (int i = 0; i < n; ++i)
    {
        const Pt &a = p[i], &b = p[(i + 1) % n];
        const float ex = b.x - a.x, ey = b.y - a.y;
        const float len = sqrtf(ex * ex + ey * ey);
        if (len < 1e-4f)
        { // degenerate edge: never the limiting one
            nx[i] = ny[i] = 0.0f;
            nc[i] = 1e9f;
            continue;
        }
        nx[i] = sgn * ey / len; // outward normal
        ny[i] = -sgn * ex / len;
        nc[i] = nx[i] * a.x + ny[i] * a.y;
    }
    const int x0 = std::max(0, (int)floorf(minx - grow - 1.0f));
    const int x1 = std::min(SCREEN_W - 1, (int)ceilf(maxx + grow + 1.0f));
    const int y0 = std::max(0, (int)floorf(miny - grow - 1.0f));
    const int y1 = std::min(SCREEN_H - 1, (int)ceilf(maxy + grow + 1.0f));
    const float m = 0.5f + grow; // coverage > 0  <=>  every edge distance < m
    for (int y = y0; y <= y1; ++y)
    {
        // exact span of this row (convex): intersect the half-planes
        float lo = (float)x0, hi = (float)x1;
        for (int i = 0; i < n && lo <= hi; ++i)
        {
            if (fabsf(nx[i]) < 1e-6f)
            {
                if (ny[i] * y - nc[i] >= m)
                    hi = lo - 1.0f; // row entirely outside this edge
                continue;
            }
            const float bound = (nc[i] + m - ny[i] * y) / nx[i];
            if (nx[i] > 0.0f)
                hi = fminf(hi, bound);
            else
                lo = fmaxf(lo, bound);
        }
        if (lo > hi)
            continue;
        uint16_t *row = buf + y * SCREEN_W;
        const int xa = std::max(x0, (int)floorf(lo)), xb = std::min(x1, (int)ceilf(hi));
        for (int x = xa; x <= xb; ++x)
        {
            float sd = -1e9f;
            for (int i = 0; i < n; ++i)
                sd = fmaxf(sd, nx[i] * x + ny[i] * y - nc[i]);
            const float cov = clamp01(0.5f + grow - sd);
            if (cov <= 0.0f)
                continue;
            row[x] = cov >= 1.0f ? pack(col, x, y) : pack(mix(unpack(row[x]), col, cov), x, y);
        }
    }
}

// ------------------------------------------------------------------ static dial -------
// Railroad minute track + 60 ticks for one pixel (exact anti-aliasing).
static Col tickShade(Col c, float dx, float dy, float d)
{
    c = mix(c, K_TRACK, clamp01(1.05f - fabsf(d - R_TRACK_OUT)));
    c = mix(c, K_TRACK, clamp01(1.05f - fabsf(d - R_TRACK_IN)));

    float ang = atan2f(dx, -dy); // 0 at 12 o'clock, clockwise
    if (ang < 0.0f)
        ang += 2.0f * (float)M_PI;
    const int k = (int)lroundf(ang * (60.0f / (2.0f * (float)M_PI))) % 60;
    const float a = k * (2.0f * (float)M_PI / 60.0f);
    const float ux = sinf(a), uy = -cosf(a);
    const float along = dx * ux + dy * uy;
    const float perp = fabsf(dx * uy - dy * ux);
    const bool quarter = (k % 15) == 0, major = (k % 5) == 0;
    const float hw = quarter ? 2.7f : (major ? 2.0f : 0.8f);
    const float rin = quarter ? R_TICK_Q_IN : (major ? R_TICK_MAJ_IN : R_TRACK_IN);
    const float cov = clamp01(hw + 0.5f - perp) * clamp01(along - rin + 0.5f) *
                      clamp01(R_TRACK_OUT - along + 0.5f);
    return cov > 0.0f ? mix(c, major ? K_WARMWHITE : K_TICK_MINOR, cov) : c;
}

// Dial background: face gradient + sheen (+ minute track), recess, brass bezel.
static void renderDialBase(uint16_t *buf, bool withTrack)
{
    const float outer2 = (R_BEZ_OUT + 0.5f) * (R_BEZ_OUT + 0.5f);
    const float lip2 = R_LIP * R_LIP;
    for (int y = 0; y < SCREEN_H; ++y)
    {
        const float dy = (float)y - FCY;
        const float sy = (float)y - (FCY - 110.0f);
        uint16_t *row = buf + y * SCREEN_W;
        for (int x = 0; x < SCREEN_W; ++x)
        {
            const float dx = (float)x - FCX;
            const float d2 = dx * dx + dy * dy;
            Col c;
            if (d2 >= outer2)
                c = K_FRAME;
            else
            {
                const float d = sqrtf(d2);
                const float t2 = d2 < lip2 ? d2 * (1.0f / (R_LIP * R_LIP)) : 1.0f;
                c = mix(K_FACE_C, K_FACE_E, t2);
                if (d > R_LIP - 18.0f)
                    c = scale(c, 1.0f - 0.6f * smooth01(R_LIP - 18.0f, R_LIP, d)); // inner shadow
                const float sx = (float)x - (FCX - 92.0f);
                const float q = 1.0f - (sx * sx + sy * sy) * (1.0f / (210.0f * 210.0f)); // glass sheen
                if (q > 0.0f)
                {
                    const float q2 = q * q;
                    c.r += 22.0f * q2;
                    c.g += 19.0f * q2;
                    c.b += 15.0f * q2;
                }
                if (withTrack && d > R_TICK_Q_IN - 2.0f && d < R_TRACK_OUT + 2.0f)
                    c = tickShade(c, dx, dy, d);
                if (d > R_LIP - 0.5f)
                    c = mix(c, K_LIP, clamp01(d - R_LIP + 0.5f));
                if (d > R_BEZ_IN - 0.5f)
                {
                    const float p = clamp01((d - R_BEZ_IN) / (R_BEZ_OUT - R_BEZ_IN));
                    const Col b = ramp3(ringShade(p, dx / d, dy / d), K_GOLD_D, K_GOLD_M, K_GOLD_L);
                    c = mix(c, b, clamp01(d - R_BEZ_IN + 0.5f));
                }
                if (d > R_BEZ_OUT - 0.5f)
                    c = mix(c, K_FRAME, clamp01(d - R_BEZ_OUT + 0.5f));
            }
            row[x] = pack(c, x, y);
        }
    }
}

static void drawNumerals(lgfx::LGFX_Sprite &s)
{
    s.loadFont(FONT_NUMERALS);
    s.setTextColor(C_WARMWHITE); // foreground only -> anti-aliased blend onto the dial
    s.setTextDatum(middle_center);
    for (int n = 1; n <= 12; ++n)
    {
        const float a = n * 30.0f * (float)M_PI / 180.0f;
        const int x = CLOCK_CX + (int)lroundf(NUM_R * sinf(a));
        const int y = CLOCK_CY - (int)lroundf(NUM_R * cosf(a));
        char buf[4];
        snprintf(buf, sizeof(buf), "%d", n);
        s.drawString(buf, x, y);
    }
    s.unloadFont();
}

// ------------------------------------------------------------------ hands + medallion --
// Faceted tapered hand: lit half toward the light, shaded half away from it. Optional ink
// outline drawn first (slightly wider and longer). The base sits under the medallion.
static void drawHandAA(float angleDeg, float len, float hw, float inkHw, float inkLen)
{
    const float a = angleDeg * (float)M_PI / 180.0f;
    const float ux = sinf(a), uy = -cosf(a);
    float px = -uy, py = ux;
    if (px * LX + py * LY < 0.0f)
    { // make (px, py) the side facing the light
        px = -px;
        py = -py;
    }
    const float bx = FCX + ux * H_BASE, by = FCY + uy * H_BASE;
    if (inkHw > 0.0f)
    {
        const Pt ink[3] = {{bx + px * inkHw, by + py * inkHw},
                           {FCX + ux * inkLen, FCY + uy * inkLen},
                           {bx - px * inkHw, by - py * inkHw}};
        fillPolyAA(s_frameBuf, ink, 3, K_INK);
    }
    const Pt b = {bx, by};
    const Pt tip = {FCX + ux * len, FCY + uy * len};
    const Pt lit[3] = {b, {bx + px * hw, by + py * hw}, tip};
    const Pt shd[3] = {b, tip, {bx - px * hw, by - py * hw}};
    fillPolyAA(s_frameBuf, lit, 3, K_RED_LIT);
    fillPolyAA(s_frameBuf, shd, 3, K_RED_SHADE);
}

// Medallion: ink edge, bevelled red ring, brass pinstripe, cream face with a soft inner
// shadow. It never changes, so it is shaded once into a cache (colour as if over the ink
// edge + coverage); each frame then just copies it, blending only the outer AA rim over
// the hands.
static constexpr int MED_R = HUB_R + 2;
static constexpr int MED_N = 2 * MED_R + 1;
static uint16_t *s_medCol = nullptr; // PSRAM, MED_N * MED_N
static uint8_t *s_medA = nullptr;

static bool buildMedallionCache()
{
    s_medCol = (uint16_t *)heap_caps_malloc(MED_N * MED_N * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    s_medA = (uint8_t *)heap_caps_malloc(MED_N * MED_N, MALLOC_CAP_SPIRAM);
    if (!s_medCol || !s_medA)
        return false;
    for (int j = 0; j < MED_N; ++j)
    {
        const int y = CLOCK_CY - MED_R + j;
        const float dy = (float)y - FCY;
        for (int i = 0; i < MED_N; ++i)
        {
            const int x = CLOCK_CX - MED_R + i;
            const float dx = (float)x - FCX;
            const int k = j * MED_N + i;
            const float d2 = dx * dx + dy * dy;
            if (d2 >= (HUB_R + 2.0f) * (HUB_R + 2.0f))
            {
                s_medA[k] = 0;
                continue;
            }
            const float d = sqrtf(d2);
            const float a = clamp01(HUB_R + 2.0f - d);
            s_medA[k] = (uint8_t)lroundf(a * 255.0f);
            if (s_medA[k] == 0)
                continue;
            Col c = K_INK;
            if (d < HUB_R + 0.5f)
            {
                const float p = clamp01((d - R_RING_IN) / (HUB_R - R_RING_IN));
                const Col ring = d > 1.0f ? ramp3(ringShade(p, dx / d, dy / d), K_RED_D, K_RED_M, K_RED_L) : K_RED_M;
                c = mix(c, ring, clamp01(HUB_R - d + 0.5f));
            }
            if (d < R_RING_IN + 0.5f)
                c = mix(c, K_GOLD_M, clamp01(R_RING_IN - d + 0.5f));
            if (d < R_CREAM + 0.5f)
            {
                const float t = d / R_CREAM;
                Col cr = mix(K_CREAM_C, K_CREAM_E, t * t);
                cr = scale(cr, 1.0f - 0.16f * smooth01(R_CREAM - 7.0f, R_CREAM, d));
                c = mix(c, cr, clamp01(R_CREAM - d + 0.5f));
            }
            s_medCol[k] = pack(c, x, y);
        }
    }
    return true;
}

static void renderMedallion(uint16_t *buf)
{
    for (int j = 0; j < MED_N; ++j)
    {
        const int y = CLOCK_CY - MED_R + j;
        uint16_t *row = buf + y * SCREEN_W + (CLOCK_CX - MED_R);
        const uint16_t *col = s_medCol + j * MED_N;
        const uint8_t *alpha = s_medA + j * MED_N;
        for (int i = 0; i < MED_N; ++i)
        {
            const uint8_t a = alpha[i];
            if (a == 255)
                row[i] = col[i];
            else if (a)
                row[i] = pack(mix(unpack(row[i]), unpack(col[i]), a * (1.0f / 255.0f)), CLOCK_CX - MED_R + i, y);
        }
    }
}

// Brass rule with a red diamond between the title and artist lines.
static void drawRule(uint16_t *buf)
{
    const float y = FCY;
    const Pt l[4] = {{FCX - 62, y - 0.7f}, {FCX - 12, y - 0.7f}, {FCX - 12, y + 0.7f}, {FCX - 62, y + 0.7f}};
    const Pt r[4] = {{FCX + 12, y - 0.7f}, {FCX + 62, y - 0.7f}, {FCX + 62, y + 0.7f}, {FCX + 12, y + 0.7f}};
    const Pt dia[4] = {{FCX, y - 5}, {FCX + 5, y}, {FCX, y + 5}, {FCX - 5, y}};
    fillPolyAA(buf, l, 4, K_RULE);
    fillPolyAA(buf, r, 4, K_RULE);
    fillPolyAA(buf, dia, 4, K_RED_M);
}

static void drawGlyph(uint16_t *buf, bool playing, bool connected)
{
    if (!connected)
        return;
    const float gx = FCX, gy = GLYPH_Y;
    if (playing)
    {
        const Pt tri[3] = {{gx - 10, gy - 13}, {gx + 14, gy}, {gx - 10, gy + 13}};
        fillPolyAA(buf, tri, 3, K_RED_M);
    }
    else
    {
        const Pt l[4] = {{gx - 11, gy - 12}, {gx - 4, gy - 12}, {gx - 4, gy + 12}, {gx - 11, gy + 12}};
        const Pt r[4] = {{gx + 4, gy - 12}, {gx + 11, gy - 12}, {gx + 11, gy + 12}, {gx + 4, gy + 12}};
        fillPolyAA(buf, l, 4, K_RED_M);
        fillPolyAA(buf, r, 4, K_RED_M);
    }
}

// ------------------------------------------------------------------ text bands --------
static bool initBand(Band &b, int y, const uint8_t *font)
{
    b.y = y;
    b.spr.setPsram(false);
    b.spr.setColorDepth(16);
    if (!b.spr.createSprite(BAND_W, BAND_H))
        return false;
    b.bg = (uint16_t *)heap_caps_malloc(BAND_W * BAND_H * sizeof(uint16_t), MALLOC_CAP_8BIT);
    if (!b.bg)
        return false;
    b.spr.loadFont(font);
    return true;
}

static void captureBandBg(Band &b)
{
    for (int r = 0; r < BAND_H; ++r)
        memcpy(b.bg + r * BAND_W, s_frameBuf + (b.y + r) * SCREEN_W + BAND_X, BAND_W * sizeof(uint16_t));
}

// Text over the cached medallion background; centred if it fits, else scrolling with
// soft edges. Always lands in s_frame; optionally also pushed straight to the panel.
static void renderBand(Band &b, bool toPanel)
{
    uint16_t *dst = (uint16_t *)b.spr.getBuffer();
    memcpy(dst, b.bg, BAND_W * BAND_H * sizeof(uint16_t));
    const char *s = b.text.c_str();
    b.spr.setTextColor(b.color); // foreground only -> anti-aliased blend onto the cream
    b.textW = b.spr.textWidth(s);
    if (b.textW <= BAND_W - 8)
    {
        b.spr.setTextDatum(middle_center);
        b.spr.drawString(s, BAND_W / 2, BAND_H / 2);
        b.scroll = 0;
    }
    else
    {
        if (b.scroll >= b.textW + BAND_GAP)
            b.scroll = 0;
        b.spr.setTextDatum(middle_left);
        const int x = BAND_FADE - b.scroll;
        b.spr.drawString(s, x, BAND_H / 2);
        b.spr.drawString(s, x + b.textW + BAND_GAP, BAND_H / 2);
        for (int r = 0; r < BAND_H; ++r)
            for (int i = 0; i < BAND_FADE; ++i)
            {
                const float a = (i + 0.5f) / BAND_FADE; // 0 at the very edge
                const int li = r * BAND_W + i, ri = r * BAND_W + (BAND_W - 1 - i);
                dst[li] = pack(mix(unpack(b.bg[li]), unpack(dst[li]), a), BAND_X + i, b.y + r);
                dst[ri] = pack(mix(unpack(b.bg[ri]), unpack(dst[ri]), a), BAND_X + BAND_W - 1 - i, b.y + r);
            }
    }
    b.spr.pushSprite(&s_frame, BAND_X, b.y);
    if (toPanel)
        b.spr.pushSprite(g, BAND_X, b.y);
}

// New text resets the scroll; returns true if the band needs redrawing.
static bool setBandText(Band &b, const String &text, uint16_t color)
{
    const bool changed = (text != b.text) || (color != b.color);
    if (text != b.text)
        b.scroll = 0;
    b.text = text;
    b.color = color;
    return changed;
}

static void medallionText(String &title, String &artist, uint16_t &artistColor)
{
    const CoreState &t = uiState();
    title = t.title;
    artist = t.artist;
    artistColor = C_INK2;
    if (!uiOnline())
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
        artist = t.playing ? "playing" : "connected";
    }
    if (!uiClockValid())
        artist = "hold to set time";
    if (volOverlayOn())
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "VOL  %d%%", (s_volValue * 100 + VOL_MAX / 2) / VOL_MAX);
        artist = buf;
        artistColor = C_RED;
    }
}

// ------------------------------------------------------------------ volume gauge ------
//  The gauge covers the bezel ring. Every ring pixel is pre-shaded once into a list: its
//  final colour with the gauge unlit (dark track) and lit (red), already blended over the
//  bezel with the exact edge coverage. A volume change then just picks per pixel, blending
//  only at the fill end and the warm-white needle.
struct GaugePx
{
    uint32_t idx;   // pixel index in the frame
    float rel;      // angle from the gauge start, radians (clockwise)
    float d;        // radius, px
    uint16_t track; // final pixel, gauge unlit here
    uint16_t lit;   // final pixel, gauge lit here
    uint8_t a;      // gauge coverage over the bezel (0..255)
};
static GaugePx *s_gauge = nullptr;
static int s_gaugeN = 0;

static bool buildGaugeCache()
{
    const float twoPi = 2.0f * (float)M_PI;
    const float sweep = VOL_ARC_SWEEP * (float)M_PI / 180.0f;
    const float start = VOL_ARC_START * (float)M_PI / 180.0f;
    const float ro = R_BEZ_OUT + 1.0f, ri = R_BEZ_IN - 1.0f;
    const int cap = (int)(M_PI * (ro * ro - ri * ri)) + 4 * SCREEN_H;
    s_gauge = (GaugePx *)heap_caps_malloc(cap * sizeof(GaugePx), MALLOC_CAP_SPIRAM);
    if (!s_gauge)
        return false;
    s_gaugeN = 0;
    for (int y = 0; y < SCREEN_H; ++y)
    {
        const float dy = (float)y - FCY;
        if (fabsf(dy) > ro)
            continue;
        const int xo = (int)ceilf(sqrtf(ro * ro - dy * dy));
        const int xi = fabsf(dy) < ri ? (int)floorf(sqrtf(ri * ri - dy * dy)) : 0;
        for (int seg = 0; seg < 2; ++seg)
        {
            const int xa = std::max(0, seg == 0 ? CLOCK_CX - xo : CLOCK_CX + xi + 1);
            const int xb = std::min(SCREEN_W - 1, seg == 0 ? CLOCK_CX - xi : CLOCK_CX + xo);
            for (int x = xa; x <= xb && s_gaugeN < cap; ++x)
            {
                const float dx = (float)x - FCX;
                const float d = sqrtf(dx * dx + dy * dy);
                const float rc = clamp01(d - R_BEZ_IN + 0.5f) * clamp01(R_BEZ_OUT - d + 0.5f);
                float rel = atan2f(dy, dx) - start;
                while (rel < 0.0f)
                    rel += twoPi;
                if (rel > sweep + (twoPi - sweep) * 0.5f)
                    rel -= twoPi; // just before the start: negative, so the end AA works
                const float a = rc * clamp01(rel * d + 0.5f) * clamp01((sweep - rel) * d + 0.5f);
                if (a <= 0.0f)
                    continue;
                const int i = y * SCREEN_W + x;
                const float sh = ringShade(clamp01((d - R_BEZ_IN) / (R_BEZ_OUT - R_BEZ_IN)), dx / d, dy / d);
                const Col face = unpack(s_faceBuf[i]);
                GaugePx &gp = s_gauge[s_gaugeN++];
                gp.idx = (uint32_t)i;
                gp.rel = rel;
                gp.d = d;
                gp.track = pack(mix(face, ramp3(sh, K_GAUGE_D, K_GAUGE_M, K_GAUGE_L), a), x, y);
                gp.lit = pack(mix(face, ramp3(sh, K_RED_D, K_RED_M, K_RED_L), a), x, y);
                gp.a = (uint8_t)lroundf(a * 255.0f);
            }
        }
    }
    return true;
}

// Gauge over the bezel in s_frame; vol < 0 restores the plain bezel from s_face.
static void renderGauge(int vol)
{
    if (vol < 0)
    {
        for (int k = 0; k < s_gaugeN; ++k)
            s_frameBuf[s_gauge[k].idx] = s_faceBuf[s_gauge[k].idx];
        return;
    }
    const float fill = (VOL_ARC_SWEEP * (float)M_PI / 180.0f) * vol / VOL_MAX;
    for (int k = 0; k < s_gaugeN; ++k)
    {
        const GaugePx &gp = s_gauge[k];
        const float fc = vol > 0 ? clamp01(gp.rel * gp.d + 0.5f) * clamp01((fill - gp.rel) * gp.d + 0.5f) : 0.0f;
        uint16_t out = gp.track;
        const int x = (int)(gp.idx % SCREEN_W), y = (int)(gp.idx / SCREEN_W);
        if (fc >= 1.0f)
            out = gp.lit;
        else if (fc > 0.0f)
            out = pack(mix(unpack(gp.track), unpack(gp.lit), fc), x, y);
        if (vol > 0)
        { // warm-white needle at the fill end
            const float nc = clamp01(1.6f - fabsf(gp.rel - fill) * gp.d) * 0.95f;
            if (nc > 0.0f)
            {
                const Col needle = mix(unpack(s_faceBuf[gp.idx]), K_WARMWHITE, gp.a * (1.0f / 255.0f));
                out = pack(mix(unpack(out), needle, nc), x, y);
            }
        }
        s_frameBuf[gp.idx] = out;
    }
}

// ------------------------------------------------------------------ full clock frame --
static bool s_profile = true; // print a timing breakdown of the next full frame

static void composeClock()
{
    if (!s_ready)
        return;
    uint32_t tp[8];
    int np = 0;
    tp[np++] = micros();
    int h, m;
    currentHM(h, m);
    memcpy(s_frameBuf, s_faceBuf, SCREEN_W * SCREEN_H * sizeof(uint16_t));
    tp[np++] = micros();

    const float minAngle = m * 6.0f;
    const float hrAngle = ((h % 12) + m / 60.0f) * 30.0f;
    drawHandAA(hrAngle, HR_LEN, HR_HW, HR_INK_HW, HR_INK_LEN);
    drawHandAA(minAngle, MIN_LEN, MIN_HW, MIN_INK_HW, MIN_INK_LEN);
    tp[np++] = micros();

    renderMedallion(s_frameBuf);
    tp[np++] = micros();
    if (!s_bandBgOk)
    { // the medallion never changes, so the band backgrounds are cached once
        captureBandBg(s_title);
        captureBandBg(s_artist);
        captureBandBg(s_center);
        s_bandBgOk = true;
    }

    const CoreState &t = uiState();
    const bool connected = t.connected && uiOnline();
    drawGlyph(s_frameBuf, t.playing, connected);

    String title, artist;
    uint16_t artistColor;
    medallionText(title, artist, artistColor);
    s_singleLine = title.length() == 0;
    if (s_singleLine)
    { // one centred line, no rule
        setBandText(s_center, artist, artistColor);
        s_title.text = "";
        s_artist.text = "";
        renderBand(s_center, false);
    }
    else
    {
        drawRule(s_frameBuf);
        setBandText(s_title, title, C_INK);
        setBandText(s_artist, artist, artistColor);
        s_center.text = "";
        renderBand(s_title, false);
        renderBand(s_artist, false);
    }
    tp[np++] = micros();

    const int want = volOverlayOn() ? s_volValue : -1;
    if (want >= 0)
        renderGauge(want);
    s_arcShownVol = want;
    tp[np++] = micros();

    s_frame.pushSprite(g, 0, 0);
    tp[np++] = micros();
    if (s_profile)
    {
        s_profile = false;
        Serial.printf("[UI] frame %u ms: copy %u, hands %u, medallion %u, text %u, gauge %u, push %u\n",
                      (unsigned)((tp[np - 1] - tp[0]) / 1000), (unsigned)((tp[1] - tp[0]) / 1000),
                      (unsigned)((tp[2] - tp[1]) / 1000), (unsigned)((tp[3] - tp[2]) / 1000),
                      (unsigned)((tp[4] - tp[3]) / 1000), (unsigned)((tp[5] - tp[4]) / 1000),
                      (unsigned)((tp[6] - tp[5]) / 1000));
    }

    s_lastMin = m;
    s_lastHour = h;
    s_lastPlaying = t.playing;
    s_lastConnected = connected;
    s_lastValid = uiClockValid();
}

// --------------------------------------------------------------- set-time screen ------
//  Laid out to fit entirely inside the round dial.
struct HitBox
{
    int x, y, w, h;
};
static const HitBox HB_H_UP = {CLOCK_CX - 130, CLOCK_CY - 132, 100, 60};
static const HitBox HB_H_DN = {CLOCK_CX - 130, CLOCK_CY + 72, 100, 60};
static const HitBox HB_M_UP = {CLOCK_CX + 30, CLOCK_CY - 132, 100, 60};
static const HitBox HB_M_DN = {CLOCK_CX + 30, CLOCK_CY + 72, 100, 60};
static const HitBox HB_DONE = {CLOCK_CX - 88, CLOCK_CY + 135, 176, 50};
static constexpr int PLATE_W = 312, PLATE_H = 116, PLATE_R = 20;
static constexpr int PLATE_X = CLOCK_CX - PLATE_W / 2, PLATE_Y = CLOCK_CY - PLATE_H / 2;

static bool inBox(const HitBox &b, int x, int y)
{
    return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

// Faceted red arrow (lit left half, shaded right half), echoing the hands.
static void drawArrowAA(const HitBox &b, bool up)
{
    const float cx = b.x + b.w / 2.0f, cy = b.y + b.h / 2.0f;
    const float s = up ? 1.0f : -1.0f;
    const Pt apex = {cx, cy - 15 * s}, mid = {cx, cy + 15 * s};
    const Pt left[3] = {apex, {cx - 26, cy + 15 * s}, mid};
    const Pt right[3] = {apex, mid, {cx + 26, cy + 15 * s}};
    fillPolyAA(s_frameBuf, left, 3, K_RED_LIT);
    fillPolyAA(s_frameBuf, right, 3, K_RED_SHADE);
}

static void drawSetTimeStatic()
{
    renderDialBase(s_frameBuf, false);

    s_frame.loadFont(FONT_LABEL);
    s_frame.setTextDatum(middle_center);
    s_frame.setTextColor(C_WARMWHITE);
    s_frame.drawString("SET TIME", CLOCK_CX, CLOCK_CY - 160);

    drawArrowAA(HB_H_UP, true);
    drawArrowAA(HB_H_DN, false);
    drawArrowAA(HB_M_UP, true);
    drawArrowAA(HB_M_DN, false);

    // cream plate: ink edge, red frame, brass pinstripe
    s_frame.fillSmoothRoundRect(PLATE_X - 2, PLATE_Y - 2, PLATE_W + 4, PLATE_H + 4, PLATE_R + 2, C_INK);
    s_frame.fillSmoothRoundRect(PLATE_X, PLATE_Y, PLATE_W, PLATE_H, PLATE_R, C_RED);
    s_frame.fillSmoothRoundRect(PLATE_X + 5, PLATE_Y + 5, PLATE_W - 10, PLATE_H - 10, PLATE_R - 5, C_GOLD);
    s_frame.fillSmoothRoundRect(PLATE_X + 7, PLATE_Y + 7, PLATE_W - 14, PLATE_H - 14, PLATE_R - 7, C_CREAM);

    // DONE: red pill with brass trim
    s_frame.fillSmoothRoundRect(HB_DONE.x - 2, HB_DONE.y - 2, HB_DONE.w + 4, HB_DONE.h + 4, HB_DONE.h / 2 + 2, C_GOLD);
    s_frame.fillSmoothRoundRect(HB_DONE.x, HB_DONE.y, HB_DONE.w, HB_DONE.h, HB_DONE.h / 2, C_RED);
    s_frame.setTextColor(C_CREAM);
    s_frame.drawString("DONE", CLOCK_CX, HB_DONE.y + HB_DONE.h / 2);
    s_frame.unloadFont();
}

static void drawSetTimeDigits()
{
    // plain rect well inside the plate's rounded interior (no AA edge to re-blend)
    s_frame.fillRect(CLOCK_CX - 140, CLOCK_CY - 44, 280, 88, C_CREAM);
    s_frame.loadFont(FONT_BIGDIGITS);
    s_frame.setTextDatum(middle_center);
    s_frame.setTextColor(C_INK);
    char buf[4];
    snprintf(buf, sizeof(buf), "%02d", s_setH);
    s_frame.drawString(buf, CLOCK_CX - 80, CLOCK_CY);
    s_frame.drawString(":", CLOCK_CX, CLOCK_CY);
    snprintf(buf, sizeof(buf), "%02d", s_setM);
    s_frame.drawString(buf, CLOCK_CX + 80, CLOCK_CY);
    s_frame.unloadFont();
    s_frame.pushSprite(g, 0, 0);
    s_setDirty = false;
}

static void drawSetTimeFull()
{
    if (!s_ready)
        return;
    drawSetTimeStatic();
    drawSetTimeDigits();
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
        s_touchStart = now; // press begins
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
    g->fillScreen(C_BLACK);

    s_face.setPsram(true);
    s_face.setColorDepth(16);
    s_faceBuf = (uint16_t *)s_face.createSprite(SCREEN_W, SCREEN_H);
    s_frame.setPsram(true);
    s_frame.setColorDepth(16);
    s_frameBuf = (uint16_t *)s_frame.createSprite(SCREEN_W, SCREEN_H);
    const bool bandsOk = initBand(s_title, TITLE_Y, FONT_TITLE) && initBand(s_artist, ARTIST_Y, FONT_ARTIST) &&
                         initBand(s_center, CENTER_Y, FONT_ARTIST);
    s_ready = s_faceBuf && s_frameBuf && bandsOk;

    uint32_t dialMs = 0;
    if (s_ready)
    {
        // How does the sprite store RGB565? (LovyanGFX keeps it byte-swapped for SPI panels.)
        s_frame.drawPixel(0, 0, (uint16_t)0xF800);
        s_swap = (s_frameBuf[0] != 0xF800);

        const uint32_t t0 = millis();
        renderDialBase(s_faceBuf, true);
        drawNumerals(s_face);
        s_ready = buildMedallionCache() && buildGaugeCache();
        dialMs = millis() - t0;
    }

    Serial.printf("[UI] panel %dx%d, sprites %s (swap=%d), dial rendered in %u ms, PSRAM free %u\n",
                  (int)g->width(), (int)g->height(), s_ready ? "ok" : "FAILED", (int)s_swap,
                  (unsigned)dialMs, (unsigned)ESP.getFreePsram());

    g_mode = MODE_CLOCK;
    const uint32_t t1 = millis();
    uiForceRedraw();
    Serial.printf("[UI] first frame in %u ms\n", (unsigned)(millis() - t1));
    g->setBrightness(BACKLIGHT_LEVEL);
}

void uiForceRedraw()
{
    if (!g)
        return;
    if (!s_ready)
    {
        g->fillScreen(C_BLACK);
        return;
    }
    if (g_mode == MODE_SET_TIME)
        drawSetTimeFull();
    else
        composeClock();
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
        if (s_setDirty && s_ready)
            drawSetTimeDigits();
        return;
    }
    if (!s_ready)
        return;

    // hands / glyph / clock-validity change -> full frame
    const CoreState &t = uiState();
    const bool connected = t.connected && uiOnline();
    int h, m;
    currentHM(h, m);
    if (m != s_lastMin || h != s_lastHour || uiClockValid() != s_lastValid || t.playing != s_lastPlaying ||
        connected != s_lastConnected)
        composeClock();

    // medallion text change -> just the bands (or a full frame if the layout flips between
    // two-line and single-line)
    String title, artist;
    uint16_t artistColor;
    medallionText(title, artist, artistColor);
    if ((title.length() == 0) != s_singleLine)
        composeClock();
    else if (s_singleLine)
    {
        if (setBandText(s_center, artist, artistColor))
            renderBand(s_center, true);
    }
    else
    {
        if (setBandText(s_title, title, C_INK))
            renderBand(s_title, true);
        if (setBandText(s_artist, artist, artistColor))
            renderBand(s_artist, true);
    }

    // scrolling (~33 fps), only for text wider than its band
    const uint32_t now = millis();
    if (now - s_lastScrollMs >= 30)
    {
        s_lastScrollMs = now;
        Band *bands[3] = {&s_title, &s_artist, &s_center};
        for (Band *b : bands)
            if (b->text.length() && b->textW > BAND_W - 8)
            {
                ++b->scroll;
                renderBand(*b, true);
            }
    }

    // volume gauge on the bezel
    const int want = volOverlayOn() ? s_volValue : -1;
    if (want != s_arcShownVol)
    {
        const uint32_t t0 = micros();
        renderGauge(want);
        const uint32_t t1 = micros();
        s_frame.pushSprite(g, 0, 0);
        s_arcShownVol = want;
        static bool once = true;
        if (once && want >= 0)
        {
            once = false;
            Serial.printf("[UI] gauge update: render %u us, push %u us (%d px)\n", (unsigned)(t1 - t0),
                          (unsigned)(micros() - t1), s_gaugeN);
        }
    }
}

// --- set-time control entry points ----------------------------------------------------
void uiEnterSetTime()
{
    currentHM(s_setH, s_setM);
    setMode(MODE_SET_TIME);
    s_setDirty = true;
    drawSetTimeFull();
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
    uiForceRedraw();
}

void uiSetTimeCancel()
{
    setMode(MODE_CLOCK);
    uiForceRedraw();
}

// ------------------------------------------------------------------ debug -------------
#if UI_DEBUG_COMMANDS
//  Single-key commands on the Serial Monitor port (the "UART" Type-C port):
//    S = screenshot (binary dump, read by tools/ui_screenshot.ps1)
//    D / d = demo state on / off (10:08, "Moonlight Highway", connected + playing)
//    P = demo play/pause    C = cycle demo connected / waiting to pair / offline
//    L = demo long title    V / v = volume gauge on (sticky) / off
//    T = set-time screen    X = leave set-time    F = time the next full frame
static void updateDemoText()
{
    s_demoState.title = s_demoLong ? "Moonlight Highway (Live at the Starlite Drive-In, 1958)" : "Moonlight Highway";
    s_demoState.artist = "The Starliners";
    s_demoState.connected = (s_demoConn == 0);
}

static void dumpScreenshot()
{
    if (!s_ready)
    {
        Serial.println("@@SHOT ERR");
        return;
    }
    Serial.flush();
    Serial.printf("\n@@SHOT %d %d\n", SCREEN_W, SCREEN_H);
    Serial.flush();
    delay(30);
    Serial.updateBaudRate(UI_SHOT_BAUD);
    delay(300); // let the PC switch baud rate too
    static uint8_t line[SCREEN_W * 3];
    for (int y = 0; y < SCREEN_H; ++y)
    {
        for (int x = 0; x < SCREEN_W; ++x)
        {
            const uint16_t v = fromRaw(s_frameBuf[y * SCREEN_W + x]);
            line[x * 3 + 0] = (uint8_t)(((v >> 11) & 31) * 255 / 31);
            line[x * 3 + 1] = (uint8_t)(((v >> 5) & 63) * 255 / 63);
            line[x * 3 + 2] = (uint8_t)((v & 31) * 255 / 31);
        }
        Serial.write(line, sizeof(line));
    }
    Serial.flush();
    delay(50);
    Serial.updateBaudRate(115200);
    delay(20);
}

void uiDebugPoll()
{
    while (Serial.available() > 0)
    {
        const int c = Serial.read();
        switch (c)
        {
        case 'S':
            dumpScreenshot();
            break;
        case 'D':
        case 'd':
            s_demo = (c == 'D');
            s_demoState.playing = true;
            updateDemoText();
            s_lastMin = -1; // force a full frame
            break;
        case 'P':
            s_demoState.playing = !s_demoState.playing;
            break;
        case 'C':
            s_demoConn = (s_demoConn + 1) % 3;
            updateDemoText();
            break;
        case 'L':
            s_demoLong = !s_demoLong;
            updateDemoText();
            break;
        case 'V':
            s_volValue = 90;
            s_volOverlayUntil = millis() + 600000; // sticky for screenshots
            break;
        case 'v':
            s_volOverlayUntil = millis();
            break;
        case 'F':
            s_profile = true; // time the next full frame
            s_lastMin = -1;
            break;
        case 'T':
            uiEnterSetTime();
            break;
        case 'X':
            uiSetTimeCancel();
            break;
        default:
            continue;
        }
        Serial.printf("[UI] debug '%c'\n", (char)c);
    }
}
#else
void uiDebugPoll() {}
#endif
