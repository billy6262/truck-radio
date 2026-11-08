# Truck Radio — Implementation & Wiring Guide

Bluetooth A2DP head-unit with a vintage **1957/59 Ford F100** round analog clock face,
current-track readout, two rotary encoders, and automatic sleep/wake off the car's ACC line.

The unit is split across **two boards** that talk over a 3-wire UART link:

| Board | Sketch | Job |
|---|---|---|
| **ESP32-WROOM-32** ("core") | `RadioCore/` | Bluetooth A2DP sink + AVRCP, I²S DAC, both rotary encoders, ACC sense, sleep/wake master |
| **Waveshare ESP32-S3-Touch-LCD-2.8C** ("display") | `RadioDisplay/` | Round 480×480 F100 dial, touch, clock (on-board PCF85063 RTC) |

The S3 has no Bluetooth Classic, so A2DP has to stay on the classic ESP32.

---

## 1. Architecture at a glance

```
 Phone ──A2DP/AVRCP──▶ ESP32-WROOM-32 (RadioCore) ──I2S──▶ PCM5102A DAC ──RCA──▶ amp ──▶ speakers
                          │   │   │
                          │   │   └── 2x rotary encoder (vol / track)
                          │   └────── ACC analog sense (sleep/wake)
                          │
                          └── UART 115200 (TX, RX, GND) ──▶ ESP32-S3-Touch-LCD-2.8C (RadioDisplay)
                                                              ├─ 2.8" round 480x480 ST7701 (RGB)
                                                              ├─ GT911 touch
                                                              └─ PCF85063 RTC
```

- **Bluetooth audio** (core): the WROOM is the A2DP **sink**. The phone streams audio and
  pushes AVRCP metadata (title/artist) and play state. The core sends transport commands and
  **absolute volume** back to the phone.
- **Link**: the core pushes playback state, track text, volume events and forwarded knob
  events to the display. The display sends back its UI mode and touch commands. The core is
  the **sleep/wake master** and tells the display when to sleep and wakes it again.
- **Display**: an anti-aliased F100-style dial with:
  - a polished brass bezel and a black dial with a railroad minute track
  - vintage serif numerals
  - faceted red hour and minute hands (no second hand)
  - a cream centre medallion with a red ring, showing the scrolling title/artist

  When the volume changes, a red **volume gauge** lights up over the bezel.
- **Clock**: the display's PCF85063 RTC keeps time through standby. With a cell on the
  board's RTC-battery header it also survives a full power loss.
- **Power**: both boards are on **constant power**. The ACC sense line on the core sleeps the
  whole radio when the key turns off and wakes it when the key turns on.

---

## 2. Bill of materials

| Qty | Part | Notes |
|----|------|-------|
| 1 | ESP32-WROOM-32 dev board | Classic ESP32 (dual-mode BT). *Not* an S3/C3, since those lack Bluetooth Classic/A2DP. |
| 1 | Waveshare **ESP32-S3-Touch-LCD-2.8C** | Round 2.8" 480×480 ST7701, GT911 touch, PCF85063 RTC, 16 MB flash / 8 MB PSRAM. |
| 1 | PCM5102A-class I²S DAC (Amazon B0DXFSYG2K) | Integrated decoder, RCA + 3.5 mm out, internal MCLK. |
| 2 | Rotary encoder EC11, 20-detent, 5-lead w/ push | A, B, common, SW, SW-common. |
| 6 | 10 kΩ resistors | External pull-ups for the encoder lines (if the breakout lacks them). |
| 1 | 100 kΩ + 1× 27 kΩ resistor | ACC voltage divider. |
| 1 | 3.3 V zener + 200 nF cap | ACC node protection. |
| 1 | 12 V → 5 V buck converter (≥1.5 A) | Powers the WROOM (VIN), the DAC, and the display board (5V on its 12-pin header). |
| — | 3-wire harness | Core ↔ display UART (TX, RX, GND). |
| — | External powered amplifier | Line-level RCA from the DAC → amp → speakers (out of firmware scope). |
| opt. | RTC backup cell | On the 2.8C's RTC-battery header (see Waveshare's docs for the cell type). Keeps the time through a full power loss. |

---

## 3. Pin maps

### 3.1 ESP32-WROOM-32 (RadioCore)

| Function | Signal | GPIO | Notes |
|---|---|---|---|
| **UART link** | TX → display | 18 | UART2 via GPIO matrix; latched HIGH in deep sleep |
| | RX ← display | 19 | |
| **I²S DAC** | BCK/SCK | 26 | |
| | WS/LRCK | 25 | |
| | DATA/DIN | 22 | no MCLK wire needed |
| **Volume enc.** | A (CLK) | 36 | input-only, ext. pull-up |
| | B (DT) | 39 | input-only, ext. pull-up |
| | SW | 34 | input-only, ext. pull-up · deep-sleep manual wake (`ext1`) |
| **Track enc.** | A (CLK) | 35 | input-only, ext. pull-up |
| | B (DT) | 14 | ext. pull-up |
| | SW | 13 | ext. pull-up |
| **ACC sense** | analog | 33 | ADC1_CH5, RTC-capable · deep-sleep ACC wake (`ext0`) |

**Free after the split:** 4, 5, 16, 17, 21, 23, 27, 32 (old display pins).
**Avoided pins:** flash 6–11, UART0 1/3, strapping 0/2/12/15. GPIO16/17 are left free so a
WROVER (PSRAM) module can still be swapped in without rewiring.
**Input-only note:** GPIO34–39 have **no internal pull-ups**. Every encoder line on those pins
needs an external ~10 kΩ pull-up to 3V3 (many encoder breakouts already include them).

### 3.2 ESP32-S3-Touch-LCD-2.8C (RadioDisplay)

Only the link and power are wired by you. Everything else is on the Waveshare board.

| 12-pin header | Name | Use |
|---|---|---|
| 1 | GND | **Link GND** / power GND |
| 2 | VBus (5V) | **5 V in** from the buck converter |
| 3 | D− (GPIO19) | **Link TX → core RX (WROOM GPIO19)** · same line as the **USB** Type-C port |
| 4 | D+ (GPIO20) | **Link RX ← core TX (WROOM GPIO18)** · deep-sleep wake (`ext1`, LOW) · same line as the **USB** Type-C port |
| 5 | GND | GND |
| 6 | 3V3 | (unused, 3.3 V output) |
| 7, 8 | SCL/SDA (GPIO7/15) | on-board I²C, leave unconnected |
| 9, 10 | TXD/RXD (GPIO43/44) | UART0, same lines as the **UART** Type-C port (flash/debug), leave unconnected |
| 11 | NC | |
| 12 | IO0 | boot strap, leave unconnected |

> **The 2.8C has two Type-C ports.** Use the one labelled **UART** (CH343P bridge) for
> flashing and the Serial Monitor. Leave the one labelled **USB** unplugged. It is the S3's
> native USB on GPIO19/20, the link pins, so it stops enumerating once the display sketch
> runs. A PC plugged into it also pulls the link line low.

On-board (fixed, for reference): RGB panel data on 3/5/8–14/17/18/21/45–48, PCLK 41,
DE 40, VSYNC 39, HSYNC 38. The ST7701 init SPI is SDA 1 / SCK 2, with CS on expander EXIO3
and reset on EXIO1. Backlight is GPIO6. The I²C bus (SDA 15 / SCL 7) carries the TCA9554
expander (0x20), GT911 touch (0x5D/0x14, INT GPIO16, reset EXIO2) and PCF85063 RTC (0x51).

---

## 4. Wiring by peripheral

### 4.1 Core ↔ display link (UART, 115200 8N1)

| WROOM-32 | → | 2.8C 12-pin header |
|---|---|---|
| GPIO18 (TX) | → | pin 4, D+ / GPIO20 (RX) |
| GPIO19 (RX) | ← | pin 3, D− / GPIO19 (TX) |
| GND | — | pin 1 (GND) |

- 3.3 V logic on both ends, so no level shifting is needed. Keep the run short and away from
  ignition and alternator wiring. Twisting each signal with a ground wire helps.
- The same wire carries the **wake signal**: on boot, the core holds its TX LOW for ~20 ms,
  which wakes the display from deep sleep.

### 4.2 DAC (PCM5102A-class, Amazon B0DXFSYG2K)

| DAC pin | → ESP32-WROOM |
|---|---|
| VIN | **5V / VIN** (board needs 5–10 V) |
| GND | GND (common with ESP32) |
| BCK / SCK | GPIO26 |
| LRCK / WS | GPIO25 |
| DATA / DIN | GPIO22 |
| MCLK | — (board generates its own) |
| FLT | leave default (normal filter) |

Output: RCA (or 3.5 mm) → **external powered amplifier** → speakers.

### 4.3 Rotary encoders (EC11, 5-lead)

Both encoders follow the same pattern. Add a 10 kΩ pull-up from each signal to 3V3 unless the
breakout already has them.

| Encoder lead | Volume | Track |
|---|---|---|
| CLK | GPIO36/SVP | GPIO35 |
| DT | GPIO39/SVN | GPIO14 |
| SW | GPIO34 | GPIO13 |
| + | 3V3 | 3V3 |
| GND | GND | GND |

Switches are **active-low** (idle high via pull-up, pressed = 0 V).

### 4.4 ACC power sense

```
   Car ACC (+12V, switched) ──[ R1 100k ]──┬──▶ GPIO33 (WROOM)
                                            │
                                     [ R2 27k ]
                                            │
                                           GND

   Protection at the node: 3.3V zener → GND,  200 nF cap → GND
```

- Divider ratio = 27 / 127 ≈ 0.213 → 12 V ≈ 2.55 V, 14.4 V (charging) ≈ 3.06 V.
- When ACC is off, the line reads ~0 V through R2.
- Firmware treats ACC as **ON** above `ACC_ON_MV` (1000 mV ≈ 4.7 V at the ACC wire), so
  engine-crank dips to ~9 V won't false-trip a sleep.
- Near 14.4 V the node sits close to the ADC's ~3.1 V full scale and the zener's soft knee.
  That's fine, because the firmware only compares against a 1 V threshold.

### 4.5 Power distribution

```
  Car CONSTANT +12V ──▶ 12V→5V buck ──┬──▶ WROOM 5V / VIN ──(onboard reg)──▶ 3.3V
                                       ├──▶ DAC VIN
                                       └──▶ 2.8C 12-pin header pin 2 (VBus 5V)
  Car SWITCHED ACC  ──▶ divider ──▶ WROOM GPIO33
  All grounds common (car GND ⟷ WROOM GND ⟷ DAC GND ⟷ 2.8C GND).
```

> A solid **common ground** between the car harness and both boards is required for the
> ACC divider and the UART link to work.

> **Flashing in the truck:** the 2.8C's header 5V pin is the same rail as its USB-C VBUS.
> Disconnect the buck's 5V from the display board, or power the truck side down, before
> plugging the display into a PC. Otherwise the buck can back-feed the PC's USB port.

Leave the 2.8C's **Li-ion battery header empty**. A cab in summer is no place for a lithium
cell, and the board runs from constant power anyway.

### 4.6 Case

The 3D-printed dash case is in [case/](case/README.md):
- The screen glass sits behind a 75 mm dash hole, under a 5 mm trim bezel.
- The case hangs on two welded dash studs.
- Power comes in through a Deutsch 4-pin bulkhead.
- There's a Fusion 360 script (saves to the "Truck Radio" project), print-ready STLs, and a fit
  check against every board.

Leave the 2.8C's **ON/OFF slide switch ON** before it goes in.

---

## 5. Firmware

Two Arduino sketches, built and flashed separately:

```
Radio/
  IMPLEMENTATION.md
  RadioCore/      -> ESP32-WROOM-32   (open RadioCore/RadioCore.ino)
  RadioDisplay/   -> ESP32-S3 2.8C    (open RadioDisplay/RadioDisplay.ino)
```

`link_protocol.h` exists in **both** folders and must stay **identical**. Arduino IDE can't
include across sketch folders. If you change it, copy it to the other folder and bump
`LINK_PROTO_VERSION`. Each side logs `VERSION MISMATCH` if the two disagree.

### 5.1 Arduino IDE settings

| Setting | RadioCore (WROOM) | RadioDisplay (2.8C) |
|---|---|---|
| Board | **ESP32 Dev Module** | **ESP32S3 Dev Module** (not the "Waveshare ESP32-S3-Touch-LCD-2.8" entry, which is a different board) |
| Flash Size | 4MB (default) | **16MB (128Mb)** |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** | **16M Flash (3MB APP/9.9MB FATFS)** |
| PSRAM | **Disabled** | **OPI PSRAM** |
| USB CDC On Boot | — | **Disabled** (Serial goes out the Type-C port labelled **UART**, via the CH343P) |
| Core Debug Level | None (Info while debugging) | None (Info while debugging) |

Built and tested to compile with **esp32 core 3.3.10**.

### 5.2 Required libraries

| Library | RadioCore | RadioDisplay |
|---|---|---|
| `ESP32-A2DP` (pschatzmann) | ✔ | |
| `arduino-audio-tools` (pschatzmann), which provides `AudioTools.h` / `I2SStream` | ✔ | |
| `ESP32Encoder` (madhephaestus) | ✔ | |
| `LovyanGFX` (lovyan03), 1.2.x+ for the ESP32-S3 RGB panel | | ✔ |

### 5.3 Build & flash
1. Install the libraries above.
2. **Core:** open `RadioCore/RadioCore.ino`, set the board options from 5.1, then compile and flash.
   If the upload fails with `Wrong boot mode detected`, the board's automatic BOOT circuit
   isn't working (true of the WROOM dev board in this build). Hold **BOOT** while the IDE
   shows `Connecting...`, and let go once it starts writing. If the board then sits at
   `waiting for download`, BOOT is still held or stuck: release it and tap **EN**.
3. **Display:** open `RadioDisplay/RadioDisplay.ino`, set the board options from 5.1, and flash
   over the 2.8C's Type-C port labelled **UART**, not the one labelled USB (see the back-feed
   note in 4.5). In Windows it shows up as "USB-Enhanced-SERIAL CH343 (COMx)". If it won't
   connect, or a bad sketch is running, hold **BOOT**, tap **RESET**, and release BOOT.
4. Serial Monitor @ 115200 on the core's USB port and on the display's **UART** port. The core prints `[LINK]`, `[BT]`,
   `[CTRL]` and `[PWR]` lines. The display prints `[IO]`, `[TOUCH]`, `[RTC]`, `[UI]` and `[LINK]` lines.

### 5.4 Module map

**RadioCore (WROOM)**

| File | Responsibility |
|---|---|
| `RadioCore.ino` | setup/loop; ACC boot gate; wires modules together |
| `config.h` | pin map, link pins/timing, behaviour constants, wiring notes |
| `link_protocol.h` | **shared** wire format: message IDs, framing, CRC, parser |
| `display_link.*` | UART link to the display: state push, knob forwarding, SLEEP/wake |
| `track_state.*` | mutex-guarded track/playback state shared BT task ↔ loop |
| `audio_bt.*` | A2DP sink → I²S, AVRCP metadata + transport + volume |
| `controls.*` | encoders (PCNT) + debounced short/long-press buttons, mode-aware routing |
| `power.*` | ACC sense + deep-sleep standby + wake sources |

**RadioDisplay (2.8C)**

| File | Responsibility |
|---|---|
| `RadioDisplay.ino` | setup/loop; wires modules together |
| `config.h` | on-board pin map, panel timing, geometry, link timing, tuning flags |
| `link_protocol.h` | **shared** wire format (identical copy) |
| `core_link.*` | UART link to the core: receives state/events, sends HELLO/MODE/CMD |
| `board_io.*` | I²C bus + TCA9554 expander (LCD/touch reset, LCD CS, buzzer off) |
| `LGFX_Config.h` | LovyanGFX device: ST7701 RGB panel (init through the expander) + backlight |
| `touch_gt911.*` | GT911 touch (polled, single point) |
| `rtc_clock.*` | PCF85063 time keeping (+ system-clock fallback if the RTC is missing) |
| `display_ui.*` | dial, medallion, volume gauge, set-time screen, touch gestures, serial debug keys |
| `ui_fonts.h` | anti-aliased VLW fonts (generated by `tools/gen_ui_fonts.py`, do not edit) |
| `standby.*` | blank + deep sleep, wake on the link RX line |
| `app_mode.h` | UI mode (clock / set-time) |

**How the dial is drawn.** The static dial (brass bezel, recess, dial gradient and glass
sheen, railroad minute track, numerals) is shaded per pixel once at boot (~0.9 s). The shader
gives exact anti-aliasing and uses ordered dithering, so the dark gradients don't band in
16-bit colour. The medallion and the volume gauge's ring pixels are pre-shaded into caches
at the same time. After that:

| Update | Cost |
|---|---|
| Minute tick or play/pause change (full frame: hands, medallion, text, push) | ~75 ms |
| Volume step | ~40 ms |
| Scrolling-text step | a few ms |

`s_frame` always mirrors the screen.

**Fonts.** DejaVu Serif Bold/Regular, rendered to anti-aliased VLW fonts by
`tools/gen_ui_fonts.py` (Python + Pillow; DejaVu ships with matplotlib). The licence is in
`third_party/LICENSE_DEJAVU.txt`. The title and artist fonts cover ASCII, Latin-1 and curly
quotes/dashes. Re-run the script to change sizes or add characters.

**Screenshots / previews.** With `UI_DEBUG_COMMANDS 1` (default), the display takes
single-key commands on its UART port:

| Key | Action |
|---|---|
| `S` | screenshot |
| `D` / `d` | demo state on / off |
| `P` | play / pause |
| `C` | cycle connected / waiting to pair / offline |
| `L` | long title |
| `V` / `v` | volume gauge on / off |
| `T` / `X` | set-time screen / leave it |
| `F` | time the next full frame |

`tools/ui_screenshot.ps1 -Port COM5 -Out shot.png -Commands "DV"` saves a PNG. Close the
Arduino Serial Monitor first.

### 5.5 Link protocol (summary)

Frame: `0xA5 | type | len | payload[len] | crc8` (CRC-8 poly 0x07 over type+len+payload).
Bad frames are dropped. Both sides resend state periodically, so the link self-heals.

| Direction | Message | Payload | When |
|---|---|---|---|
| core → display | `CORE_HELLO` | proto version | boot, and in reply to `DISP_HELLO` |
| core → display | `STATE` | flags (connected, playing), volume | on change + every 500 ms |
| core → display | `TRACK` | title, artist (≤120 bytes each, UTF-8) | on change + every 3 s |
| core → display | `VOLUME` | volume | volume knob moved → show gauge |
| core → display | `INPUT` | src (vol/trk), kind (rotate/short/long), delta | knob events the display handles |
| core → display | `SLEEP` | — | entering standby |
| display → core | `DISP_HELLO` | proto version | boot / while the core is silent (every 500 ms) |
| display → core | `MODE` | clock / set-time | on change + every 1 s |
| display → core | `CMD` | play-pause / next / prev | touch actions |
| display → core | `SLEEP_ACK` | — | about to deep-sleep |

---

## 6. Controls & behaviour

| Action | Result |
|---|---|
| Volume knob rotate | Volume ± (AVRCP absolute; phone tracks the knob). A red gauge sweeps over the bezel and the medallion shows `VOL nn%` for 1.5 s. |
| Volume knob press | Standby, both boards (instant screen blank) |
| Track knob rotate | Next / previous track (one detent = one skip) |
| Track knob short press | Play / pause |
| Track knob long press (≥600 ms) | Open the time-set screen |
| Screen short tap (anywhere) | Play / pause |
| Screen touch-and-hold (≥600 ms) | Open the time-set screen |
| In set-time: track rotate | Hour ± |
| In set-time: volume rotate | Minute ± |
| In set-time: on-screen ▲/▼ | Hour / minute ± |
| In set-time: track press / DONE | Save & exit |
| In set-time: volume press | Cancel & exit |

**Knob routing:** the knobs are wired to the core. In clock mode the core acts on them directly,
so audio control keeps working even if the display is down. While the display shows the
set-time screen, it reports `MODE = set-time` and the core forwards every knob event to it.
If the display goes silent for 3 s, the core hands the knobs back to audio.

Tuning knobs:
- **Core `config.h`:** `VOL_STEP`, `ENC_COUNTS_PER_DETENT`, `BTN_DEBOUNCE_MS`,
  `BTN_LONGPRESS_MS`, `ACC_ON_MV`, `ACC_OFF_DEBOUNCE_MS`.
- **Display `config.h`:** `BTN_LONGPRESS_MS` (touch hold), `VOL_OVERLAY_MS`, `BACKLIGHT_LEVEL`,
  `LINK_LOST_SLEEP_MS`.

---

## 7. Clock / time keeping

- Time is **manual-set** and lives on the display board's **PCF85063 RTC**. The display reads
  it twice a second. The core doesn't track time at all.
- The RTC keeps counting while both boards are in standby, since they're on constant power.
  With a cell on the 2.8C's **RTC-battery header**, it also survives a full power loss.
- The RTC's oscillator-stop flag marks the time as invalid after it lost power. The medallion
  then prompts "hold to set time". Setting the time clears the flag.
- Fallback: if the RTC doesn't answer on I²C, the display uses the ESP32 system clock plus a
  deep-sleep-retained flag (the old single-board behaviour).

---

## 8. Sleep / wake logic

**Going to sleep** (ACC low for `ACC_OFF_DEBOUNCE_MS` = 1.5 s, or a volume-knob press):
1. The core sends `SLEEP`, repeating for up to 500 ms until it gets `SLEEP_ACK`.
2. The display ACKs, blanks, puts the ST7701 into sleep-in, latches the backlight pin LOW,
   and holds the touch controller in reset. It then waits for its RX line to idle HIGH, arms
   **`ext1` wake on GPIO20 going LOW** (internal pull-up kept on), and deep-sleeps.
3. The core latches its TX (GPIO18) **HIGH** through deep sleep, so the display isn't woken by
   accident, and disconnects Bluetooth. It then arms its wake sources and deep-sleeps:
   - `ext0`: ACC line going **HIGH** (car turned on). This is armed **only when ACC is
     currently off**, otherwise it would fire immediately.
   - `ext1`: volume-knob push going **LOW** (manual wake). Always armed.

**Waking:**
1. ACC on or a knob press wakes the core, which reboots. The **boot gate** samples ACC for
   ~300 ms.
2. If ACC is on, the core pulls its TX **LOW for ~20 ms**. This wakes the display, which boots
   and sends `DISP_HELLO`, and the core answers with a full state sync.
   `set_auto_reconnect(true)` reconnects the last phone.
3. If ACC is off:
   - **Cold start** (power just applied, both boards awake): the core sends `SLEEP` to the
     display and goes back to sleep.
   - **Knob wake with the key off:** the core goes straight back to sleep *without touching the
     link*, so the sleeping display isn't woken.

**Display fail-safe:** if the display hears nothing from the core for `LINK_LOST_SLEEP_MS`
(15 s), it goes to standby on its own. The core's next wake pulse brings it back. With no
core attached, tap the display's **RESET** button to wake it. Set `LINK_LOST_SLEEP_MS 0`
while bench-testing the display without the core.

**Held-low guard:** if the link line is still low when the display goes to standby, it wakes
when the line goes **high** instead of low. That happens with a PC on the "USB" Type-C port,
or with the core wired but powered off. Without this guard it would wake at once and loop.
It logs `link RX held low`.

---

## 9. Known risks & first-power-on checks

The display firmware compiles but **has not run on hardware yet**. The panel init sequence,
pin map and timings come from Waveshare's wiki and community configs reported working on the
2.8C. Expect to tune some of these on first light (all in `RadioDisplay/config.h`):

- **Red and blue swapped** (the hands should be red): set `LCD_SWAP_RB 1`.
- **Only vertical rainbow stripes (found on first flash, fixed):** the HSYNC/VSYNC polarity
  was inverted. LovyanGFX's `hsync_polarity`/`vsync_polarity` set the sync lines' **idle**
  level, and the ST7701 needs them idle high (1). Timing now matches a known-good driver for
  this board: 8 MHz, HSYNC 8/10/50, VSYNC 2/18/8.
- **Image jitters, shifts or tears:** lower `LCD_PCLK_HZ`, or stop drawing so much to PSRAM
  per frame. A higher pixel clock means more PSRAM bandwidth.
- **Touch lands in the wrong place:** set `TOUCH_SWAP_XY` / `TOUCH_INVERT_X` / `TOUCH_INVERT_Y`.
- **Display serial says `TCA9554 ... NOT FOUND` or `GT911 NOT FOUND`:** check the board
  variant. The expander is expected at 0x20.

Other notes:
- **GPIO19/20 on the S3** are its native-USB D−/D+, wired to the Type-C port labelled
  **USB**. The firmware uses them as the link UART, so that port goes dead once the display
  sketch runs. That's expected. Flash and debug through the port labelled **UART** (CH343P
  on GPIO43/44). Found on first flash: with a PC on the USB port, the display boot-looped
  every ~15 s. Its sleep wake pin (GPIO20) was held low by the PC, so it woke the instant it
  slept. The held-low guard in section 8 now prevents that.
- **Encoder direction:** if volume or track feels reversed, swap A/B for that encoder in the
  core's `config.h`.
- **ACC transients:** keep the 3.3 V zener + cap on the divider node, because automotive lines
  see load-dump and alternator spikes.
- **DAC power:** must be 5 V (VIN), never 3.3 V.
- **WROOM RAM** is much less tight now that the display code is gone. A WROVER swap still
  needs no rewiring (the link avoids GPIO16/17).

---

## 10. Bench test checklist

1. **Display alone** (set `LINK_LOST_SLEEP_MS 0`): flash via the **UART** port, then check that Serial shows the
   expander, touch and RTC as ok. The dial renders with **red** hands and the medallion shows
   "radio offline". Touch-and-hold opens set-time. Set the time and confirm the hands move.
2. **Core alone:** flash, check the boot banner and `[LINK] UART2 up`. Pair the phone to
   **"Truck Radio"** and play music, and you should get clean audio from the DAC/amp.
3. **Link:** wire TX/RX/GND and restore `LINK_LOST_SLEEP_MS 15000`. Within ~1 s of boot,
   the display logs `core link up` and the medallion shows the track.
4. Change track on the phone → the title/artist update within ~1 s.
5. Volume knob → phone volume changes, the bezel gauge sweeps, and `VOL nn%` shows.
6. Track knob: one detent = one skip, short press = play/pause, long press = set-time. In
   set-time the knobs set hour/minute, track press saves, volume press cancels.
7. Screen tap → play/pause. Hold → set-time.
8. Volume-knob press → both screens blank and both boards sleep. Press again → the core wakes,
   the display wakes, and the phone reconnects. The time is still correct.
9. Pull ACC low (simulate key-off) → both sleep after ~1.5 s. Raise ACC → both wake.
10. Power-cycle everything with ACC low → both boards end up asleep.
11. Run 30+ min and watch heap/PSRAM in both Serial logs for leaks.
