# Truck Radio — Implementation & Wiring Guide

ESP32 Bluetooth A2DP head-unit with a vintage **1957/59 Ford F100** round analog clock face,
current-track readout, two rotary encoders, and automatic sleep/wake off the car's ACC line.

---

## 1. Architecture at a glance

```
 Phone ──A2DP/AVRCP──▶ ESP32-WROOM-32 ──I2S──▶ PCM5102A-class DAC ──RCA──▶ external amp ──▶ speakers
                           │  │  │
                           │  │  └── SPI ──▶ ST7796S 320x480 display (LovyanGFX)
                           │  └───── I2C ──▶ FT6336U capacitive touch
                           │
                    ┌──────┴───────────────────────────┐
                    │ 2x rotary encoder (vol / track)   │
                    │ ACC analog sense (sleep/wake)     │
                    └───────────────────────────────────┘
```

- **Bluetooth audio**: classic ESP32 is the A2DP **sink**; the phone streams audio and pushes
  AVRCP metadata (title/artist/album) + play state. The ESP32 sends transport commands
  (play/pause/next/prev) and **absolute volume** back to the phone.
- **Display**: LovyanGFX draws a round ivory dial, red hour+minute hands (no second hand),
  vintage serif numerals, and a centre medallion with the scrolling track title/artist.
- **Controls**: volume knob (rotate = volume, press = standby), track knob
  (rotate = next/prev, short press = play/pause, long press = set time). Tap the dial centre
  to open the time-set screen.
- **Power**: the unit is on **constant power**; an analog **ACC sense** line sleeps the radio
  when the key is off and wakes it (deep-sleep `ext0`) when the key turns on.

---

## 2. Bill of materials

| Qty | Part | Notes |
|----|------|-------|
| 1 | ESP32-WROOM-32 dev board | Classic ESP32 (dual-mode BT). *Not* an S3/C3 — those lack Bluetooth Classic/A2DP. |
| 1 | LCDwiki MSP4031 4.0" display | ST7796S 320×480 SPI + FT6336U capacitive touch (I²C). |
| 1 | PCM5102A-class I²S DAC (Amazon B0DXFSYG2K) | Integrated decoder, RCA + 3.5 mm out, internal MCLK. |
| 2 | Rotary encoder EC11, 20-detent, 5-lead w/ push | A, B, common, SW, SW-common. |
| 6 | 10 kΩ resistors | External pull-ups for the encoder lines (if the breakout lacks them). |
| 1 | 100 kΩ + 1× 22 kΩ resistor | ACC voltage divider. |
| 1 | 3.3 V zener + 100 nF cap | ACC node protection. |
| 1 | 12 V → 5 V buck converter (≥1 A) | Powers ESP32 (5V/VIN) and DAC from constant 12 V. |
| — | External powered amplifier | Line-level RCA from the DAC → amp → speakers (out of firmware scope). |

---

## 3. Full pin map (ESP32-WROOM-32)

| Function | Signal | GPIO | Notes |
|---|---|---|---|
| **Display SPI** | SCK | 18 | VSPI/SPI3 |
| | MOSI (SDI) | 23 | |
| | MISO (SDO) | 19 | optional — SD/register read only |
| | LCD_CS | 5 | |
| | DC (RS) | 17 | |
| | RST | 16 | **shared** with touch reset |
| | BL (LED) | 32 | PWM backlight |
| **Touch (I²C)** | SDA | 21 | FT6336U @ 0x38 |
| | SCL | 27 | |
| | INT | 4 | |
| | RST | — | tie to LCD_RST (GPIO16) |
| **I²S DAC** | BCK/SCK | 26 | |
| | WS/LRCK | 25 | |
| | DATA/DIN | 22 | no MCLK wire needed |
| **Volume enc.** | A | 36 | input-only, ext. pull-up |
| | B | 39 | input-only, ext. pull-up |
| | SW | 34 | input-only, ext. pull-up · deep-sleep wake (`ext1`) |
| **Track enc.** | A | 35 | input-only, ext. pull-up |
| | B | 37 | input-only, ext. pull-up |
| | SW | 38 | input-only, ext. pull-up |
| **ACC sense** | analog | 33 | ADC1_CH5, RTC-capable · deep-sleep wake (`ext0`) |

**Avoided pins:** flash 6–11, UART0 1/3, strapping 0/2/12/15.
**Input-only note:** GPIO34–39 have **no internal pull-ups** — every encoder A/B/SW line
needs an external ~10 kΩ pull-up to 3V3 (many encoder breakout boards already include them).

---

## 4. Wiring by peripheral

### 4.1 Display + touch (LCDwiki MSP4031, 14-pin header)

| Module pin | Label | → ESP32 |
|---|---|---|
| 1 | VCC | **5V** (level-shifted board; 3.3V dims the backlight) |
| 2 | GND | GND |
| 3 | LCD_CS | GPIO5 |
| 4 | LCD_RST | GPIO16 |
| 5 | LCD_RS (DC) | GPIO17 |
| 6 | SDI (MOSI) | GPIO23 |
| 7 | SCK | GPIO18 |
| 8 | LED (BL) | GPIO32 |
| 9 | SDO (MISO) | GPIO19 (optional) |
| 10 | CTP_SCL | GPIO27 |
| 11 | CTP_RST | GPIO16 (tie to LCD_RST) |
| 12 | CTP_SDA | GPIO21 |
| 13 | CTP_INT | GPIO4 |
| 14 | SD_CS | leave unconnected (SD unused) |

### 4.2 DAC (PCM5102A-class, Amazon B0DXFSYG2K)

| DAC pin | → ESP32 |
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

Both encoders share the same pattern. Add a 10 kΩ pull-up from each signal to 3V3 unless the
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
   Car ACC (+12V, switched) ──[ R1 100k ]──┬──▶ GPIO33
                                            │
                                     [ R2 27k ]
                                            │
                                           GND

   Protection at the node: 3.3V zener → GND,  200 nF cap → GND
```

- Divider ratio ≈ 0.18 → 12 V ≈ 2.16 V, 14.4 V ≈ 2.6 V (safely under 3.3 V).
- When ACC is off the line reads ~0 V through R2.
- Firmware treats ACC as **ON** above `ACC_ON_MV` (1000 mV ≈ 5.5 V at the ACC wire), so
  engine-crank dips to ~9 V won't false-trip a sleep.

### 4.5 Power distribution

```
  Car CONSTANT +12V ──▶ 12V→5V buck ──┬──▶ ESP32 5V / VIN ──(onboard reg)──▶ 3.3V
                                       └──▶ DAC VIN
  Car SWITCHED ACC  ──▶ divider ──▶ GPIO33
  All grounds common (car GND ⟷ ESP32 GND ⟷ DAC GND ⟷ display GND).
```

> A solid **common ground** between the car harness and the electronics is required for the
> ACC divider to read correctly.

---

## 5. Firmware

### 5.1 Arduino IDE settings
- Board: **ESP32 Dev Module**
- Partition Scheme: **Huge APP (3 MB No OTA / 1 MB SPIFFS)** — A2DP is large
- PSRAM: **Disabled**
- Core Debug Level: None (Info while debugging)
- Upload speed: 921600 (drop to 115200 if flashing is flaky)

### 5.2 Required libraries
- `ESP32-A2DP` (pschatzmann)
- `arduino-audio-tools` (pschatzmann) — provides `AudioTools.h` / `I2SStream`
- `LovyanGFX` (lovyan03)
- `ESP32Encoder` (madhephaestus)

### 5.3 Build & flash
1. Open the `Radio` folder in Arduino IDE (sketch entry: `Radio.ino`).
2. Install the four libraries above.
3. Set board/partition/PSRAM as in 5.1.
4. Compile, then flash. If it won't enter bootloader: hold **BOOT**, tap **EN/RST**, release BOOT.

### 5.4 Module map

| File | Responsibility |
|---|---|
| `Radio.ino` | setup/loop; ACC boot gate; wires modules together |
| `config.h` | pin map, geometry, behaviour constants, wiring notes |
| `LGFX_Config.h` | LovyanGFX device config (ST7796S + FT6336U) |
| `track_state.*` | mutex-guarded track/playback state shared BT↔UI |
| `audio_bt.*` | A2DP sink → I²S, AVRCP metadata + transport + volume |
| `controls.*` | encoders (PCNT) + debounced short/long-press buttons |
| `clock_time.*` | manual-set time, persisted across deep sleep |
| `power.*` | ACC sense + deep-sleep standby + wake sources |
| `display_ui.*` | clock face, track medallion, overlays, set-time screen |

---

## 6. Controls & behaviour

| Action | Result |
|---|---|
| Volume knob rotate | Volume ± (AVRCP absolute; phone tracks the knob), brief on-screen VOL overlay |
| Volume knob press | Enter deep-sleep standby (instant screen blank) |
| Track knob rotate | Next / previous track (one detent = one skip) |
| Track knob short press | Play / pause |
| Track knob long press (≥600 ms) | Open time-set screen |
| Tap dial centre | Open time-set screen |
| In set-time: track rotate | Hour ± |
| In set-time: volume rotate | Minute ± |
| In set-time: track press / DONE | Save & exit |
| In set-time: volume press | Cancel & exit |

Tuning knobs live in `config.h`: `VOL_STEP`, `ENC_COUNTS_PER_DETENT`, `BTN_DEBOUNCE_MS`,
`BTN_LONGPRESS_MS`, `ACC_ON_MV`, `ACC_OFF_DEBOUNCE_MS`.

---

## 7. Clock / time keeping

- Time is **manual-set** (no RTC chip). It is held in the ESP32 system clock, which keeps
  running through deep sleep, so the time **survives standby/wake** cycles.
- A magic flag in RTC-retained memory (`clock_time.cpp`) tracks whether the time was ever set;
  it is cleared only on a **full power loss**, after which the medallion prompts
  "tap centre to set time".

---

## 8. Sleep / wake logic (`power.cpp`)

- **Boot gate**: on start, if ACC reads OFF (sampled ~300 ms), the radio deep-sleeps
  immediately without spinning up display/BT.
- **Runtime**: `powerUpdate()` polls ACC each loop; if ACC stays below `ACC_ON_MV` for
  `ACC_OFF_DEBOUNCE_MS` (1.5 s), it enters standby.
- **Wake sources armed before sleeping**:
  - `ext0` — ACC line going **HIGH** (car turned on). Armed **only when ACC is currently off**,
    otherwise it would trigger instantly.
  - `ext1` — volume-knob push going **LOW** (manual wake). Always armed.
- On wake the ESP32 reboots; `set_auto_reconnect(true)` reconnects to the last phone.

---

## 9. Known risks & follow-ups

- **WROOM RAM**: A2DP + display are RAM-heavy. If the centre medallion sprite fails to
  allocate, text falls back to direct draw. If it's too tight overall, move to an
  **ESP32-WROVER (PSRAM)** — no wiring changes.
- **Touch orientation**: if X/Y feel mirrored/rotated, adjust `offset_rotation` in
  `LGFX_Config.h`.
- **Encoder direction**: if volume/track feels reversed, swap A/B for that encoder in
  `config.h`.
- **ACC transients**: keep the 3.3 V zener + cap on the divider node; automotive lines see
  load-dump/alternator spikes.
- **DAC power**: must be 5 V (VIN), never 3.3 V.

---

## 10. Bench test checklist

1. Flash; open Serial @ 115200 → see boot banner.
2. Pair phone to **"Truck Radio"**; play music → clean audio from the DAC/amp.
3. Change track on phone → centre title/artist updates within ~1 s.
4. Volume knob rotates phone volume; VOL overlay shows.
5. Track knob: one detent = one skip; short press play/pause; long press → set-time.
6. Set time via touch/encoders → returns to clock; verify it holds across a standby/wake.
7. Volume-knob press → instant blank + deep sleep; press again → wakes + reconnects.
8. Pull ACC low (simulate key-off) → sleeps after ~1.5 s. Raise ACC → wakes.
9. Run 30+ min; watch heap in Serial for leaks/fragmentation.
