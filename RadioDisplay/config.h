// =====================================================================================
//  Truck Radio - RadioDisplay (Waveshare ESP32-S3-Touch-LCD-2.8C)
//  Central configuration: pin map, geometry, and behaviour constants for the display board.
//
//  SYSTEM SPLIT
//    - RadioCore    (ESP32-WROOM-32): Bluetooth A2DP, DAC, encoders, ACC, sleep/wake master.
//    - RadioDisplay (this sketch)   : round 480x480 F100 dial, touch, RTC clock.
//    The two boards talk over UART (see link_protocol.h).
//
//  ON-BOARD HARDWARE (fixed by the Waveshare board)
//    - ESP32-S3R8, 16 MB flash, 8 MB OPI PSRAM
//    - 2.8" round IPS 480x480, ST7701 over 16-bit RGB565 parallel; ST7701 init via a
//      3-wire SPI whose CS/RESET sit on the TCA9554 I/O expander
//    - GT911 capacitive touch, PCF85063 RTC (with RTC-battery header), TCA9554 expander,
//      all on one I2C bus (GPIO15 SDA / GPIO7 SCL)
//
//  ARDUINO IDE SETTINGS
//    Board            : "ESP32S3 Dev Module"
//    Flash Size       : 16MB (128Mb)
//    PSRAM            : "OPI PSRAM"
//    Partition Scheme : "16M Flash (3MB APP/9.9MB FATFS)"
//    USB CDC On Boot  : Disabled   (Serial goes out the "UART" Type-C port via the CH343P)
//    The board has TWO Type-C ports. Flash and run the Serial Monitor (115200) on the one
//    labelled "UART". Leave the one labelled "USB" unplugged: it is the S3's native USB on
//    GPIO19/20, which this sketch uses for the link, so it goes dead once the sketch runs.
//    Bad sketch / can't connect: hold BOOT, tap RESET, release BOOT, then upload.
//
//  REQUIRED LIBRARIES (Library Manager)
//    - LovyanGFX             (lovyan03)  -- 1.2.x or newer (ESP32-S3 RGB panel support)
// =====================================================================================
#pragma once

// ---- UART link to RadioCore (ESP32-WROOM-32) -----------------------------------------
//  UART1 on the 12-pin header's D-/D+ pins (used as plain GPIO; these are also the "USB"
//  Type-C port's data lines). Debug Serial is UART0 -> CH343P -> "UART" Type-C port, so
//  debug and the link work at the same time. Do not move the link to GPIO43/44 (header
//  pins 9/10): those are the "UART" port's lines.
//      S3 GPIO20 (header pin 4, "D+")  RX <-- WROOM GPIO18 TX
//      S3 GPIO19 (header pin 3, "D-")  TX --> WROOM GPIO19 RX
//      S3 GND    (header pin 1 or 5)  --- WROOM GND
//  GPIO20 is RTC-capable, so it is also the deep-sleep wake pin (ext1, wake on LOW).
#define PIN_LINK_RX 20
#define PIN_LINK_TX 19
#define LINK_HELLO_PERIOD_MS 500   // resend HELLO this often until the core answers
#define LINK_MODE_PERIOD_MS 1000   // resend MODE this often (heartbeat)
#define LINK_OFFLINE_MS 3000       // no frame from the core this long -> show "radio offline"
#define LINK_LOST_SLEEP_MS 15000   // ...and this long -> standby (0 = never, for bench work)

// ---- I2C bus (expander, touch, RTC) --------------------------------------------------
#define PIN_I2C_SDA 15
#define PIN_I2C_SCL 7
#define I2C_FREQ 400000
#define I2C_ADDR_TCA9554 0x20
#define I2C_ADDR_PCF85063 0x51
// GT911 answers on 0x5D or 0x14 depending on INT level at reset; both are probed.

// ---- TCA9554 expander bits (Waveshare's EXIO1..EXIO8 = bits 0..7) ---------------------
#define EXIO_LCD_RST 0 // EXIO1
#define EXIO_TP_RST 1  // EXIO2
#define EXIO_LCD_CS 2  // EXIO3
#define EXIO_SD_CS 3   // EXIO4 (TF card unused -> held high)
#define EXIO_BUZZER 7  // EXIO8 (held low = silent)

// ---- Touch (GT911) -------------------------------------------------------------------
#define PIN_TP_INT 16
#define TOUCH_SWAP_XY 0   // set to 1 if taps land mirrored across the diagonal
#define TOUCH_INVERT_X 0  // set to 1 if taps land mirrored left/right
#define TOUCH_INVERT_Y 0  // set to 1 if taps land mirrored top/bottom
#define TOUCH_POLL_MS 15

// ---- LCD (ST7701, RGB565 parallel) ---------------------------------------------------
#define PIN_LCD_BL 6     // backlight, PWM, active high
#define PIN_LCD_SPI_SDA 1 // ST7701 3-wire init bus (shared with the unused TF card)
#define PIN_LCD_SPI_SCK 2
#define PIN_LCD_PCLK 41
#define PIN_LCD_DE 40
#define PIN_LCD_VSYNC 39
#define PIN_LCD_HSYNC 38
//  Data lines, named as on the Waveshare wiki (panel R0 and B0 are not connected).
#define PIN_LCD_B1 5
#define PIN_LCD_B2 45
#define PIN_LCD_B3 48
#define PIN_LCD_B4 47
#define PIN_LCD_B5 21
#define PIN_LCD_G0 14
#define PIN_LCD_G1 13
#define PIN_LCD_G2 12
#define PIN_LCD_G3 11
#define PIN_LCD_G4 10
#define PIN_LCD_G5 9
#define PIN_LCD_R1 46
#define PIN_LCD_R2 3
#define PIN_LCD_R3 8
#define PIN_LCD_R4 18
#define PIN_LCD_R5 17
#define LCD_SWAP_RB 0 // set to 1 if red and blue come out swapped (hands should be RED)

//  RGB timing, copied from a Waveshare-demo-derived ESP-IDF driver for this exact board
//  (Marine-Displays, ESP32-S3_2.8in_IPS_LCD_Round_Display/src/Display_ST7701.h). The sync
//  lines idle HIGH (active-low pulses), as in ESP-IDF's defaults; see LGFX_Config.h.
//  8 MHz gives ~29 fps refresh. Raising it adds PSRAM bandwidth pressure (risk of drift).
#define LCD_PCLK_HZ 8000000
#define LCD_PCLK_ACTIVE_NEG 0 // 0 = data clocked out on PCLK rising edge (as the reference)
#define LCD_HSYNC_PULSE 8
#define LCD_HSYNC_BACK 10
#define LCD_HSYNC_FRONT 50
#define LCD_VSYNC_PULSE 2
#define LCD_VSYNC_BACK 18
#define LCD_VSYNC_FRONT 8

// ---- Display geometry (round panel: everything lives inside the 480 px circle) -------
#define SCREEN_W 480
#define SCREEN_H 480
#define CLOCK_CX 240 // clock centre X
#define CLOCK_CY 240 // clock centre Y
#define CLOCK_R 236  // outer radius of the gold bezel (a hair inside the glass edge)

// ---- Behaviour tuning ----------------------------------------------------------------
#define VOL_MAX 127
#define BTN_LONGPRESS_MS 600     // touch hold time to open the set-time screen
#define VOL_OVERLAY_MS 1500      // how long the volume arc / readout stays up
#define BACKLIGHT_LEVEL 255      // 0..255

// ---- UI debug ------------------------------------------------------------------------
//  Single-key commands on the Serial Monitor port: S = screenshot (for
//  tools/ui_screenshot.ps1), D/d = demo state on/off, V/v = volume gauge, T = set-time...
//  (full list in display_ui.cpp). Harmless in normal use; set 0 to compile it out.
#define UI_DEBUG_COMMANDS 1
#define UI_SHOT_BAUD 921600      // screenshot dump speed (switches back to 115200 after)
