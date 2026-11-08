// =====================================================================================
//  LovyanGFX device for the Waveshare ESP32-S3-Touch-LCD-2.8C:
//    - Panel : ST7701, 480x480 round, 16-bit RGB565 parallel (LovyanGFX Bus_RGB), with the
//              frame buffer in PSRAM
//    - Init  : 3-wire 9-bit SPI on GPIO1/GPIO2, but CHIP-SELECT and RESET are on the
//              TCA9554 expander -- LovyanGFX's stock Panel_ST7701 needs real GPIOs there,
//              so this file adds a small panel class that drives them through board_io.
//    - Light : PWM backlight on GPIO6
//  Touch (GT911) is NOT attached here; it is read directly in touch_gt911.cpp so that one
//  I2C driver (Arduino Wire) owns the bus shared with the RTC and the expander.
// =====================================================================================
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <driver/gpio.h>
#include <rom/ets_sys.h>

#include "config.h"
#include "board_io.h"

// ST7701 init sequence for this panel (Waveshare's vendor sequence). Checked byte-for-byte
// against a Waveshare-demo-derived driver for the 2.8C (Marine-Displays Display_ST7701.cpp).
// Format: cmd, nargs [| 0x80 = delay byte follows], args..., [delay ms]; ends with 0xFF,0xFF.
static constexpr uint8_t ST7701_DLY = 0x80;
static constexpr uint8_t ST7701_WS28C_INIT[] = {
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x13, // Command2 BK3
    0xEF, 1, 0x08,
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x10, // Command2 BK0
    0xC0, 2, 0x3B, 0x00,
    0xC1, 2, 0x10, 0x0C,
    0xC2, 2, 0x07, 0x0A,
    0xC7, 1, 0x00,
    0xCC, 1, 0x10,
    0xCD, 1, 0x08,
    0xB0, 16, 0x05, 0x12, 0x98, 0x0E, 0x0F, 0x07, 0x07, 0x09, // positive gamma
    /*     */ 0x09, 0x23, 0x05, 0x52, 0x0F, 0x67, 0x2C, 0x11,
    0xB1, 16, 0x0B, 0x11, 0x97, 0x0C, 0x12, 0x06, 0x06, 0x08, // negative gamma
    /*     */ 0x08, 0x22, 0x03, 0x51, 0x11, 0x66, 0x2B, 0x0F,
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x11, // Command2 BK1
    0xB0, 1, 0x5D,
    0xB1, 1, 0x3E,
    0xB2, 1, 0x81,
    0xB3, 1, 0x80,
    0xB5, 1, 0x4E,
    0xB7, 1, 0x85,
    0xB8, 1, 0x20,
    0xC1, 1, 0x78,
    0xC2, 1, 0x78,
    0xD0, 1, 0x88,
    0xE0, 3, 0x00, 0x00, 0x02,
    0xE1, 11, 0x06, 0x30, 0x08, 0x30, 0x05, 0x30, 0x07, 0x30, 0x00, 0x33, 0x33,
    0xE2, 12, 0x11, 0x11, 0x33, 0x33, 0xF4, 0x00, 0x00, 0x00, 0xF4, 0x00, 0x00, 0x00,
    0xE3, 4, 0x00, 0x00, 0x11, 0x11,
    0xE4, 2, 0x44, 0x44,
    0xE5, 16, 0x0D, 0xF5, 0x30, 0xF0, 0x0F, 0xF7, 0x30, 0xF0,
    /*     */ 0x09, 0xF1, 0x30, 0xF0, 0x0B, 0xF3, 0x30, 0xF0,
    0xE6, 4, 0x00, 0x00, 0x11, 0x11,
    0xE7, 2, 0x44, 0x44,
    0xE8, 16, 0x0C, 0xF4, 0x30, 0xF0, 0x0E, 0xF6, 0x30, 0xF0,
    /*     */ 0x08, 0xF0, 0x30, 0xF0, 0x0A, 0xF2, 0x30, 0xF0,
    0xE9, 2, 0x36, 0x01,
    0xEB, 7, 0x00, 0x01, 0xE4, 0xE4, 0x44, 0x88, 0x40,
    0xED, 16, 0xFF, 0x10, 0xAF, 0x76, 0x54, 0x2B, 0xCF, 0xFF,
    /*     */ 0xFF, 0xFC, 0xB2, 0x45, 0x67, 0xFA, 0x01, 0xFF,
    0xEF, 6, 0x08, 0x08, 0x08, 0x45, 0x3F, 0x54,
    0xFF, 5 | ST7701_DLY, 0x77, 0x01, 0x00, 0x00, 0x00, 120, // back to Command1
    0x11, 0 | ST7701_DLY, 120,                               // sleep out
    0x3A, 1, 0x66,                                           // 18-bit interface (RGB666)
    0x36, 1, 0x00,                                           // MADCTL: normal scan, RGB
    0x35, 1, 0x00,                                           // tearing effect line on
    0x29, 0,                                                 // display on
    0xFF, 0xFF,
};

class Panel_ST7701_WS28C : public lgfx::Panel_RGB
{
public:
    bool init(bool use_reset) override
    {
        // Hardware reset through the expander (LCD_RST = EXIO1).
        exioWrite(EXIO_LCD_RST, false);
        delay(10);
        exioWrite(EXIO_LCD_RST, true);
        delay(120);

        if (!lgfx::Panel_RGB::init(use_reset)) // starts the RGB bus + PSRAM frame buffer
            return false;

        spiBegin();
        command_list(ST7701_WS28C_INIT);
        spiEnd();
        return true;
    }

    // Display off + sleep in, so the panel draws minimal current in standby.
    void sleepIn()
    {
        spiBegin();
        writeCommand(0x28, 1); // display off
        delay(20);
        writeCommand(0x10, 1); // sleep in
        delay(120);
        spiEnd();
    }

    // 9-bit 3-wire SPI: first bit is D/C (0 = command, 1 = data), then 8 bits MSB first.
    void writeCommand(uint32_t data, uint_fast8_t len) override
    {
        do
        {
            write9(false, data & 0xFF);
            data >>= 8;
        } while (--len);
    }
    void writeData(uint32_t data, uint_fast8_t len) override
    {
        do
        {
            write9(true, data & 0xFF);
            data >>= 8;
        } while (--len);
    }

private:
    void spiBegin()
    {
        pinMode(PIN_LCD_SPI_SCK, OUTPUT);
        pinMode(PIN_LCD_SPI_SDA, OUTPUT);
        gpio_set_level((gpio_num_t)PIN_LCD_SPI_SCK, 0);
        gpio_set_level((gpio_num_t)PIN_LCD_SPI_SDA, 0);
        exioWrite(EXIO_LCD_CS, false);
    }
    void spiEnd()
    {
        gpio_set_level((gpio_num_t)PIN_LCD_SPI_SCK, 0);
        exioWrite(EXIO_LCD_CS, true);
    }
    static void write9(bool dc, uint8_t v)
    {
        const uint16_t word = (dc ? 0x100 : 0) | v;
        for (int8_t bit = 8; bit >= 0; --bit)
        {
            gpio_set_level((gpio_num_t)PIN_LCD_SPI_SCK, 0);
            gpio_set_level((gpio_num_t)PIN_LCD_SPI_SDA, (word >> bit) & 1);
            ets_delay_us(1);
            gpio_set_level((gpio_num_t)PIN_LCD_SPI_SCK, 1); // panel samples on the rising edge
            ets_delay_us(1);
        }
        gpio_set_level((gpio_num_t)PIN_LCD_SPI_SCK, 0); // end low so mode-0/1 both latch the last bit
    }
};

class LGFX : public lgfx::LGFX_Device
{
    Panel_ST7701_WS28C _panel;
    lgfx::Bus_RGB _bus;
    lgfx::Light_PWM _light;

public:
    LGFX()
    {
        { // --- Panel ---
            auto cfg = _panel.config();
            cfg.memory_width = SCREEN_W;
            cfg.memory_height = SCREEN_H;
            cfg.panel_width = SCREEN_W;
            cfg.panel_height = SCREEN_H;
            cfg.offset_x = 0;
            cfg.offset_y = 0;
            cfg.offset_rotation = 0;
            _panel.config(cfg);

            auto det = _panel.config_detail();
            det.use_psram = 1;
            det.pin_cs = -1; // on the expander, driven by Panel_ST7701_WS28C
            det.pin_sclk = PIN_LCD_SPI_SCK;
            det.pin_mosi = PIN_LCD_SPI_SDA;
            _panel.config_detail(det);
        }
        { // --- RGB bus (pin_d0 = LSB of RGB565 = blue LSB) ---
            auto cfg = _bus.config();
            cfg.panel = &_panel;
#if LCD_SWAP_RB
            const int8_t lo[5] = {PIN_LCD_R1, PIN_LCD_R2, PIN_LCD_R3, PIN_LCD_R4, PIN_LCD_R5};
            const int8_t hi[5] = {PIN_LCD_B1, PIN_LCD_B2, PIN_LCD_B3, PIN_LCD_B4, PIN_LCD_B5};
#else
            const int8_t lo[5] = {PIN_LCD_B1, PIN_LCD_B2, PIN_LCD_B3, PIN_LCD_B4, PIN_LCD_B5};
            const int8_t hi[5] = {PIN_LCD_R1, PIN_LCD_R2, PIN_LCD_R3, PIN_LCD_R4, PIN_LCD_R5};
#endif
            const int8_t gr[6] = {PIN_LCD_G0, PIN_LCD_G1, PIN_LCD_G2, PIN_LCD_G3, PIN_LCD_G4, PIN_LCD_G5};
            for (int i = 0; i < 5; ++i)
                cfg.pin_data[i] = lo[i];
            for (int i = 0; i < 6; ++i)
                cfg.pin_data[5 + i] = gr[i];
            for (int i = 0; i < 5; ++i)
                cfg.pin_data[11 + i] = hi[i];

            cfg.pin_henable = PIN_LCD_DE;
            cfg.pin_vsync = PIN_LCD_VSYNC;
            cfg.pin_hsync = PIN_LCD_HSYNC;
            cfg.pin_pclk = PIN_LCD_PCLK;
            cfg.freq_write = LCD_PCLK_HZ;

            // LovyanGFX 1.2.25 Bus_RGB writes these straight into LCD_CAM's *_IDLE_POL bits,
            // i.e. they are the IDLE level, not the active level. The ST7701 wants active-low
            // sync pulses (ESP-IDF default: hsync/vsync idle high), so both must be 1.
            // With 0 the panel sees inverted syncs and shows only vertical rainbow stripes.
            cfg.hsync_polarity = 1;
            cfg.hsync_pulse_width = LCD_HSYNC_PULSE;
            cfg.hsync_back_porch = LCD_HSYNC_BACK;
            cfg.hsync_front_porch = LCD_HSYNC_FRONT;
            cfg.vsync_polarity = 1;
            cfg.vsync_pulse_width = LCD_VSYNC_PULSE;
            cfg.vsync_back_porch = LCD_VSYNC_BACK;
            cfg.vsync_front_porch = LCD_VSYNC_FRONT;
            cfg.de_idle_high = 0;
            // Bus_RGB ignores pclk_active_neg and uses pclk_idle_high as the PCLK *output edge*
            // (LCD_CK_OUT_EDGE); the idle level is always low. So the edge setting goes here.
            cfg.pclk_active_neg = LCD_PCLK_ACTIVE_NEG;
            cfg.pclk_idle_high = LCD_PCLK_ACTIVE_NEG;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        { // --- Backlight ---
            auto cfg = _light.config();
            cfg.pin_bl = PIN_LCD_BL;
            cfg.invert = false;
            cfg.freq = 12000;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }

    void panelSleep() { _panel.sleepIn(); }
};
