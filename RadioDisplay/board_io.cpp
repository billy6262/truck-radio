// =====================================================================================
//  On-board I/O implementation (I2C bus + TCA9554 expander).
// =====================================================================================
#include "board_io.h"
#include "config.h"

#include <Wire.h>

// TCA9554 registers
static constexpr uint8_t TCA_REG_OUTPUT = 0x01;
static constexpr uint8_t TCA_REG_CONFIG = 0x03; // 1 = input, 0 = output

static uint8_t s_out = 0; // shadow of the expander output register
static bool s_exioOk = false;

bool i2cProbe(uint8_t addr)
{
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

bool i2cWriteReg8(uint8_t addr, uint8_t reg, const uint8_t *data, size_t len)
{
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (len)
        Wire.write(data, len);
    return Wire.endTransmission() == 0;
}

bool i2cReadReg8(uint8_t addr, uint8_t reg, uint8_t *data, size_t len)
{
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom(addr, (uint8_t)len) != len)
        return false;
    for (size_t i = 0; i < len; ++i)
        data[i] = (uint8_t)Wire.read();
    return true;
}

bool boardIoBegin()
{
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ);

    // Outputs: LCD reset, touch reset, LCD CS, TF CS, buzzer. The rest (IMU / RTC interrupt
    // lines) stay inputs. Write the output levels first, then flip the pins to outputs, so
    // nothing glitches: resets released, chip-selects idle high, buzzer silent.
    const uint8_t outMask = (1u << EXIO_LCD_RST) | (1u << EXIO_TP_RST) | (1u << EXIO_LCD_CS) |
                            (1u << EXIO_SD_CS) | (1u << EXIO_BUZZER);
    s_out = (1u << EXIO_LCD_RST) | (1u << EXIO_TP_RST) | (1u << EXIO_LCD_CS) | (1u << EXIO_SD_CS);
    const uint8_t cfg = (uint8_t)~outMask;

    s_exioOk = i2cWriteReg8(I2C_ADDR_TCA9554, TCA_REG_OUTPUT, &s_out, 1) &&
               i2cWriteReg8(I2C_ADDR_TCA9554, TCA_REG_CONFIG, &cfg, 1);
    Serial.printf("[IO] TCA9554 expander %s\n", s_exioOk ? "ok" : "NOT FOUND (check I2C)");
    return s_exioOk;
}

void exioWrite(uint8_t bit, bool level)
{
    if (level)
        s_out |= (uint8_t)(1u << bit);
    else
        s_out &= (uint8_t)~(1u << bit);
    i2cWriteReg8(I2C_ADDR_TCA9554, TCA_REG_OUTPUT, &s_out, 1);
}
