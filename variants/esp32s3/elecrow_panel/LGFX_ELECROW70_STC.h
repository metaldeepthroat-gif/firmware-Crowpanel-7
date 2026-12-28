#pragma once

// CrowPanel Advance 7.0" (4.3" / 5.0" same family), hardware revision V1.2 and newer.
// Backlight and touch reset are handled by an on-board STC8H1K28 co-processor at I2C 0x30
// (instead of the TCA9534 IO expander used by V1.0).
// Init sequence and timings taken from Elecrow's V1.3/V1.4/V1.5 PlatformIO example.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Wire.h>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>

#ifndef FREQ_WRITE
#define FREQ_WRITE 18000000
#endif

#define STC8_ADDR 0x30
#define STC8_BL_OFF 245 // value range 0..245: 0 = brightest, 245 = backlight off
#define STC8_TOUCH_ENABLE 250
#define GT911_ADDR 0x5D
#define GT911_INT_PIN 1

namespace stc8
{
inline bool present(uint8_t addr)
{
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

inline bool send(uint8_t value)
{
    Wire.beginTransmission(STC8_ADDR);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

// Meshtastic brightness 0..255 -> STC8 value 245..0
inline uint8_t toStc(uint8_t brightness)
{
    return (uint8_t)(STC8_BL_OFF - ((uint32_t)brightness * STC8_BL_OFF) / 255);
}

inline void startup()
{
    // Same wake-up sequence as Elecrow's example, but bounded (theirs loops forever)
    for (int i = 0; i < 10; i++) {
        if (present(STC8_ADDR) && present(GT911_ADDR))
            break;
        send(STC8_TOUCH_ENABLE);
        pinMode(GT911_INT_PIN, OUTPUT);
        digitalWrite(GT911_INT_PIN, LOW);
        delay(120);
        pinMode(GT911_INT_PIN, INPUT);
        delay(100);
    }
}
} // namespace stc8

class Light_STC8 : public lgfx::ILight
{
  public:
    bool init(uint8_t brightness) override
    {
        stc8::startup();
        setBrightness(brightness);
        return true;
    }
    void setBrightness(uint8_t brightness) override
    {
        _last = brightness;
        stc8::send(stc8::toStc(brightness));
    }
    uint8_t last(void) const { return _last; }

  private:
    uint8_t _last = 255;
};

class LGFX_ELECROW70_STC : public lgfx::LGFX_Device
{
    lgfx::Bus_RGB _bus_instance;
    lgfx::Panel_RGB _panel_instance;
    lgfx::Touch_GT911 _touch_instance;
    Light_STC8 _light_instance;

  public:
    const uint16_t screenWidth = 800;
    const uint16_t screenHeight = 480;

    bool hasButton(void) { return false; }

    LGFX_ELECROW70_STC(void)
    {
        {
            auto cfg = _panel_instance.config();
            cfg.memory_width = screenWidth;
            cfg.memory_height = screenHeight;
            cfg.panel_width = screenWidth;
            cfg.panel_height = screenHeight;
            cfg.offset_x = 0;
            cfg.offset_y = 0;
            cfg.offset_rotation = 0;
            _panel_instance.config(cfg);
        }
        {
            auto cfg = _panel_instance.config_detail();
            cfg.use_psram = 1;
            _panel_instance.config_detail(cfg);
        }
        {
            auto cfg = _bus_instance.config();
            cfg.panel = &_panel_instance;
            cfg.pin_d0 = GPIO_NUM_21;  // B0
            cfg.pin_d1 = GPIO_NUM_47;  // B1
            cfg.pin_d2 = GPIO_NUM_48;  // B2
            cfg.pin_d3 = GPIO_NUM_45;  // B3
            cfg.pin_d4 = GPIO_NUM_38;  // B4
            cfg.pin_d5 = GPIO_NUM_9;   // G0
            cfg.pin_d6 = GPIO_NUM_10;  // G1
            cfg.pin_d7 = GPIO_NUM_11;  // G2
            cfg.pin_d8 = GPIO_NUM_12;  // G3
            cfg.pin_d9 = GPIO_NUM_13;  // G4
            cfg.pin_d10 = GPIO_NUM_14; // G5
            cfg.pin_d11 = GPIO_NUM_7;  // R0
            cfg.pin_d12 = GPIO_NUM_17; // R1
            cfg.pin_d13 = GPIO_NUM_18; // R2
            cfg.pin_d14 = GPIO_NUM_3;  // R3
            cfg.pin_d15 = GPIO_NUM_46; // R4

            cfg.pin_henable = GPIO_NUM_42;
            cfg.pin_vsync = GPIO_NUM_41;
            cfg.pin_hsync = GPIO_NUM_40;
            cfg.pin_pclk = GPIO_NUM_39;
            cfg.freq_write = FREQ_WRITE;

            // V1.3+ timings from Elecrow's example (the V1.0 driver uses polarity 0)
            cfg.hsync_polarity = 1;
            cfg.hsync_front_porch = 8;
            cfg.hsync_pulse_width = 4;
            cfg.hsync_back_porch = 8;

            cfg.vsync_polarity = 1;
            cfg.vsync_front_porch = 8;
            cfg.vsync_pulse_width = 4;
            cfg.vsync_back_porch = 8;

            cfg.pclk_idle_high = 1;
            _bus_instance.config(cfg);
        }
        _panel_instance.setBus(&_bus_instance);

        _panel_instance.setLight(&_light_instance);

        {
            auto cfg = _touch_instance.config();
            cfg.x_min = 0;
            cfg.x_max = 800;
            cfg.y_min = 0;
            cfg.y_max = 480;
            cfg.pin_int = -1;
            cfg.pin_rst = -1;
            cfg.bus_shared = true;
            cfg.offset_rotation = 0;

            cfg.i2c_port = 0;
            cfg.i2c_addr = GT911_ADDR;
            cfg.pin_sda = GPIO_NUM_15;
            cfg.pin_scl = GPIO_NUM_16;
            cfg.freq = 400000;
            _touch_instance.config(cfg);
            _panel_instance.setTouch(&_touch_instance);
        }

        setPanel(&_panel_instance);
    }

    void sleep(void)
    {
        stc8::send(STC8_BL_OFF);
        _panel->setSleep(true);
    }
    void wakeup(void)
    {
        _panel->setSleep(false);
        stc8::send(stc8::toStc(_light_instance.last()));
    }
};
