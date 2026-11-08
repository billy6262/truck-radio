// =====================================================================================
//  Truck Radio - RadioCore (ESP32-WROOM-32)
//  Central configuration: pin map and behaviour constants for the radio-core board.
//
//  SYSTEM SPLIT
//    - RadioCore    (this sketch, classic ESP32-WROOM-32): Bluetooth A2DP sink + AVRCP,
//                   I2S DAC, both rotary encoders, ACC sense, sleep/wake master.
//    - RadioDisplay (ESP32-S3-Touch-LCD-2.8C): round dial UI, touch, RTC clock.
//    The two boards talk over UART (see link_protocol.h).
//
//  HARDWARE ON THIS BOARD
//    - Brain  : classic ESP32-WROOM-32 (dual-mode Bluetooth for A2DP; the S3 cannot do A2DP)
//    - DAC    : Amazon B0DXFSYG2K integrated I2S decoder (PCM5102A-class)
//               4 wires: GND, LRCK(WS), DATA(DIN), BCK(SCK). Generates its own MCLK.
//               Power the DAC from 5V/VIN (needs 5-10V), NOT 3.3V. Common ground.
//    - 2x rotary encoder (5-lead EC11, 20 detent) with push switch.
//               GPIO34-39 are input-only with NO internal pull-ups -> add EXTERNAL ~10k
//               pull-ups to 3V3 on every encoder line (many breakout boards include them).
//    - UART link to the display board (3 wires: TX, RX, GND).
//
//  ARDUINO IDE SETTINGS
//    Board            : "ESP32 Dev Module"
//    Partition Scheme : "Huge APP (3MB No OTA/1MB SPIFFS)"   (A2DP is large)
//    PSRAM            : Disabled
//    Core Debug Level : None (or Info while debugging)
//
//  REQUIRED LIBRARIES (Library Manager)
//    - ESP32-A2DP            (pschatzmann)
//    - arduino-audio-tools   (pschatzmann)   -> provides AudioTools.h / I2SStream
//    - ESP32Encoder          (madhephaestus)
// =====================================================================================
#pragma once

// ---- UART link to RadioDisplay (ESP32-S3-Touch-LCD-2.8C) -----------------------------
//  Uses UART2 routed through the GPIO matrix. GPIO18/19 were the display SPI SCK/MISO on
//  the single-board build; they are not used by PSRAM, so a WROVER swap still needs no
//  rewiring.
//      WROOM GPIO18 (TX) --> S3 GPIO20 (12-pin header pin 4, "D+")
//      WROOM GPIO19 (RX) <-- S3 GPIO19 (12-pin header pin 3, "D-")
//      WROOM GND         --- S3 GND   (12-pin header pin 1 or 5)
//  The TX line is latched HIGH during deep sleep so the display does not see a false
//  wake edge; a deliberate ~20 ms LOW pulse on boot is what wakes the display.
#define PIN_LINK_TX 18
#define PIN_LINK_RX 19
#define LINK_WAKE_PULSE_MS 20
#define LINK_STATE_PERIOD_MS 500   // resend STATE (connected/playing/volume) this often
#define LINK_TRACK_PERIOD_MS 3000  // resend TRACK (title/artist) this often
#define LINK_DISPLAY_TIMEOUT_MS 3000 // no frame from display this long -> treat UI as MODE_CLOCK
#define LINK_SLEEP_ACK_WAIT_MS 500 // max wait for the display to acknowledge SLEEP

// ---- I2S to DAC (PCM5102A-class integrated board) ------------------------------------
//  IMPORTANT: these use a DAC_ prefix, NOT PIN_I2S_BCK / PIN_I2S_WS. The arduino-audio-tools
//  library defines its own PIN_I2S_BCK (14) and PIN_I2S_WS (15). Because this header is
//  included before <AudioTools.h>, those library defaults would silently OVERRIDE ours and
//  the I2S clocks come out on GPIO14/15 instead of 26/25 -> the DAC gets no BCK/WS -> silence.
#define PIN_DAC_BCK 26 // -> BCK / SCK
#define PIN_DAC_WS 25  // -> LRCK / WS
#define PIN_DAC_DIN 22 // -> DATA / DIN
//  DAC VIN -> ESP32 5V/VIN, DAC GND -> ESP32 GND, no MCLK wire needed, leave FLT default.

// ---- Rotary encoders (EXTERNAL 10k pull-ups required on 34/35/36/39) -----------------
#define PIN_VOL_A 36  // volume encoder channel A (CLK)
#define PIN_VOL_B 39  // volume encoder channel B (DT)
#define PIN_VOL_SW 34 // volume push -> STANDBY. Also the deep-sleep manual-wake pin (ext1).
#define PIN_TRK_A 35  // track encoder channel A (CLK)
#define PIN_TRK_B 14  // track encoder channel B (DT)
#define PIN_TRK_SW 13 // track push -> play/pause (long press -> set time)

// ---- Car ACC (accessory) power sense -------------------------------------------------
//  The head-unit is on CONSTANT power. This analog line senses the car's SWITCHED ACC
//  line so the radio sleeps when the key is off and wakes when it turns on.
//
//  Wiring (voltage divider drops +12V to a safe ADC level):
//      ACC(+12V) --[ R1 100k ]--+--[ R2 27k ]-- GND        node --> GPIO33
//      ratio 27/127 ~0.213  ->  12V => ~2.55V,  14.4V (charging) => ~3.06V
//  Protection on the node: 3.3V zener to GND + 200nF cap to GND.
//  GPIO33 is ADC1_CH5 and RTC-capable, so it doubles as the ext0 deep-sleep wake pin.
#define PIN_ACC_SENSE 33
#define ACC_ON_MV 1000           // ADC millivolts above which ACC counts as ON (~4.7V at the ACC wire)
#define ACC_OFF_DEBOUNCE_MS 1500 // ACC must stay low this long before sleeping (rides out cranking)

// ---- Bluetooth -----------------------------------------------------------------------
#define BT_DEVICE_NAME "Truck Radio"

// ---- Behaviour tuning ----------------------------------------------------------------
#define VOL_MAX 127
#define VOL_START 64            // volume on first boot (0..127)
#define VOL_STEP 4              // AVRCP volume units per encoder detent
#define ENC_COUNTS_PER_DETENT 4 // full-quadrature counts per physical detent
#define BTN_DEBOUNCE_MS 40
#define BTN_LONGPRESS_MS 600
#define TRK_SKIP_LOCKOUT_MS 350 // min time between track skips; detents inside it are dropped
