// =====================================================================================
//  LovyanGFX device configuration for the LCDwiki MSP4031 module:
//    - Panel  : ST7796S over 4-wire SPI (VSPI / SPI3)
//    - Touch  : FT6336U over I2C (FT5x06-compatible driver), address 0x38
//    - Light  : PWM backlight
// =====================================================================================
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class LGFX : public lgfx::LGFX_Device
{
    lgfx::Panel_ST7796 _panel;
    lgfx::Bus_SPI _bus;
    lgfx::Light_PWM _light;
    lgfx::Touch_FT5x06 _touch; // FT6336U is register-compatible with the FT5x06 driver

public:
    LGFX()
    {
        { // --- SPI bus ---
            auto cfg = _bus.config();
            cfg.spi_host = SPI3_HOST; // VSPI on the classic ESP32
            cfg.spi_mode = 0;
            cfg.freq_write = 40000000;
            cfg.freq_read = 16000000;
            cfg.spi_3wire = false;
            cfg.use_lock = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk = PIN_LCD_SCK;
            cfg.pin_mosi = PIN_LCD_MOSI;
            cfg.pin_miso = PIN_LCD_MISO;
            cfg.pin_dc = PIN_LCD_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        { // --- Panel ---
            auto cfg = _panel.config();
            cfg.pin_cs = PIN_LCD_CS;
            cfg.pin_rst = PIN_LCD_RST;
            cfg.pin_busy = -1;
            cfg.panel_width = SCREEN_W;
            cfg.panel_height = SCREEN_H;
            cfg.offset_x = 0;
            cfg.offset_y = 0;
            cfg.offset_rotation = 0;
            cfg.dummy_read_pixel = 8;
            cfg.dummy_read_bits = 1;
            cfg.readable = true;
            cfg.invert = false;
            cfg.rgb_order = false;
            cfg.dlen_16bit = false;
            cfg.bus_shared = true;
            _panel.config(cfg);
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
        { // --- Touch (FT6336U) ---
            auto cfg = _touch.config();
            cfg.x_min = 0;
            cfg.x_max = SCREEN_W - 1;
            cfg.y_min = 0;
            cfg.y_max = SCREEN_H - 1;
            cfg.pin_int = PIN_TP_INT;
            cfg.pin_rst = -1; // shared with the LCD reset line
            cfg.bus_shared = false;
            cfg.offset_rotation = 0;
            cfg.i2c_port = 0;
            cfg.i2c_addr = 0x38;
            cfg.pin_sda = PIN_TP_SDA;
            cfg.pin_scl = PIN_TP_SCL;
            cfg.freq = 400000;
            _touch.config(cfg);
            _panel.setTouch(&_touch);
        }
        setPanel(&_panel);
    }
};
