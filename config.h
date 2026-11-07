// =====================================================================================
//  Truck Radio - ESP32 Bluetooth radio with vintage Ford F100 clock face
//  Central configuration: pin map, geometry, and behavior constants.
//
//  HARDWARE
//    - Brain : classic ESP32-WROOM-32 (dual-mode Bluetooth for A2DP)
//    - Display: LCDwiki MSP4031  (ST7796S 320x480 SPI + FT6336U capacitive touch I2C)
//    - DAC    : Amazon B0DXFSYG2K integrated I2S decoder (PCM5102A-class)
//               4 wires: GND, LRCK(WS), DATA(DIN), BCK(SCK). Generates its own MCLK.
//               Power the DAC from 5V/VIN (needs 5-10V), NOT 3.3V. Common ground.
//    - 2x rotary encoder (5-lead EC11, 20 detent) with push switch.
//               Encoder A/B/SW use input-only pins 34-39 -> add EXTERNAL ~10k pull-ups
//               to 3V3 on every encoder line (many breakout boards already include them).
//
//  ARDUINO IDE SETTINGS
//    Board            : "ESP32 Dev Module"
//    Partition Scheme : "Huge APP (3MB No OTA/1MB SPIFFS)"   (A2DP is large)
//    PSRAM            : Disabled
//    Core Debug Level : None (or Info while debugging)
//
//  REQUIRED LIBRARIES (Library Manager unless noted)
//    - ESP32-A2DP            (pschatzmann)
//    - arduino-audio-tools   (pschatzmann)   -> provides AudioTools.h / I2SStream
//    - LovyanGFX             (lovyan03)
//    - ESP32Encoder          (madhephaestus)
// =====================================================================================
#pragma once

// ---- Display SPI (ST7796S) -----------------------------------------------------------
#define PIN_LCD_SCK 18
#define PIN_LCD_MOSI 23
#define PIN_LCD_MISO 19 // optional (SD / register read); safe to leave connected
#define PIN_LCD_CS 5
#define PIN_LCD_DC 17
#define PIN_LCD_RST 16 // shared with capacitive-touch reset
#define PIN_LCD_BL 32  // backlight (PWM)

// ---- Capacitive touch (FT6336U, I2C) -------------------------------------------------
#define PIN_TP_SDA 21
#define PIN_TP_SCL 27
#define PIN_TP_INT 4
// touch reset is tied to PIN_LCD_RST on the wiring harness

// ---- I2S to DAC (PCM5102A-class integrated board) ------------------------------------
//  IMPORTANT: these use a DAC_ prefix, NOT PIN_I2S_BCK / PIN_I2S_WS. The arduino-audio-tools
//  library defines its own PIN_I2S_BCK (14) and PIN_I2S_WS (15). Because this header is
//  included before <AudioTools.h>, those library defaults would silently OVERRIDE ours and
//  the I2S clocks come out on GPIO14/15 instead of 26/25 -> the DAC gets no BCK/WS -> silence.
#define PIN_DAC_BCK 26  // -> BCK / SCK
#define PIN_DAC_WS 25   // -> LRCK / WS
#define PIN_DAC_DIN 22  // -> DATA / DIN
//  DAC VIN -> ESP32 5V/VIN, DAC GND -> ESP32 GND, no MCLK wire needed, leave FLT default.

// ---- Rotary encoders (input-only pins, EXTERNAL 10k pull-ups required) ----------------
#define PIN_VOL_A 36  // volume encoder channel A
#define PIN_VOL_B 39  // volume encoder channel B
#define PIN_VOL_SW 34 // volume push -> STANDBY. Also the deep-sleep wake pin (ext0).
#define PIN_TRK_A 35  // track encoder channel A
#define PIN_TRK_B 14  // track encoder channel B
#define PIN_TRK_SW 13 // track push -> play/pause (long press -> set time)

// ---- Car ACC (accessory) power sense -------------------------------------------------
//  The head-unit is on CONSTANT power. This analog line senses the car's SWITCHED ACC
//  line so the radio sleeps when the key is off and wakes when it turns on.
//
//  Wiring (voltage divider drops +12V to a safe ADC level):
//      ACC(+12V) --[ R1 100k ]--+--[ R2 22k ]-- GND        node --> GPIO33
//      ratio ~0.18  ->  12V => ~2.16V,  14.4V => ~2.6V  (stays < 3.3V)
//  Recommended protection on the node: 3.3V zener to GND + 100nF cap to GND.
//  GPIO33 is ADC1_CH5 and RTC-capable, so it doubles as the ext0 deep-sleep wake pin.
#define PIN_ACC_SENSE 33
#define ACC_ON_MV 1000           // ADC millivolts above which ACC counts as ON (~5.5V in)
#define ACC_OFF_DEBOUNCE_MS 1500 // ACC must stay low this long before sleeping (rides out cranking)

// ---- Display geometry ----------------------------------------------------------------
#define SCREEN_W 320
#define SCREEN_H 480
#define CLOCK_CX 160 // clock centre X
#define CLOCK_CY 240 // clock centre Y
#define CLOCK_R 150  // outer radius of dial

// ---- Bluetooth -----------------------------------------------------------------------
#define BT_DEVICE_NAME "Truck Radio"

// ---- Behaviour tuning ----------------------------------------------------------------
#define VOL_MAX 127
#define VOL_START 64            // volume on first boot (0..127)
#define VOL_STEP 4              // AVRCP volume units per encoder detent
#define ENC_COUNTS_PER_DETENT 4 // full-quadrature counts per physical detent
#define BTN_DEBOUNCE_MS 40
#define BTN_LONGPRESS_MS 600
