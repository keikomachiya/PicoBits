#pragma once

#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <hardware/pwm.h>
#include <hardware/clocks.h>

// ============================================================================
// PicoBits ST7789 240x240 Display (Hardware SPI1 + DMA + PWM Backlight)
// Uses NO PIO state machines, leaving all PIO blocks free for 4-bit SDIO.
// ============================================================================
#ifndef PICOBITS_LCD_FREQ
// 75 MHz target (with clk_peri = clk_sys):
//   - Pico 2 @ 150 MHz -> 75.0 MHz SPI1
//   - Pico 1 @ 200 MHz -> 50.0 MHz SPI1
//   - Pico 1 @ 250 MHz -> 62.5 MHz SPI1
#define PICOBITS_LCD_FREQ 75000000
#endif

static constexpr uint8_t PB_PIN_LCD_DC   = 8;
static constexpr uint8_t PB_PIN_LCD_CS   = 9;
static constexpr uint8_t PB_PIN_LCD_SCLK = 10;
static constexpr uint8_t PB_PIN_LCD_MOSI = 11;
static constexpr uint8_t PB_PIN_LCD_RST  = 12;
static constexpr uint8_t PB_PIN_LCD_BL   = 13;

class LGFX_PicoBits : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 _panel;
  lgfx::Bus_SPI      _bus;
  lgfx::Light_PWM    _light;

 public:
  LGFX_PicoBits() {
    {
      auto cfg = _bus.config();
      cfg.spi_host   = 1;                  // Hardware SPI1
      cfg.spi_mode   = 0;
      cfg.freq_write = PICOBITS_LCD_FREQ;
      cfg.freq_read  = 16000000;
      cfg.pin_sclk   = PB_PIN_LCD_SCLK;    // GP10
      cfg.pin_mosi   = PB_PIN_LCD_MOSI;    // GP11
      cfg.pin_miso   = -1;                 // Not connected
      cfg.pin_dc     = PB_PIN_LCD_DC;      // GP8
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }

    {
      auto cfg = _panel.config();
      cfg.pin_cs           = PB_PIN_LCD_CS;   // GP9
      cfg.pin_rst          = PB_PIN_LCD_RST;  // GP12
      cfg.pin_busy         = -1;
      cfg.panel_width      = 240;
      cfg.panel_height     = 240;
      cfg.memory_width     = 240;
      cfg.memory_height    = 320;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 16;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = false;
      cfg.invert           = true;   // ST7789 1.54" IPS requires INVON
      cfg.rgb_order        = false;  // false = MAD_BGR (matches TFT_eSPI TFT_BGR)
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = false;  // Dedicated SPI1 bus (SD uses SPI0/SDIO)
      _panel.config(cfg);
    }

    {
      auto cfg = _light.config();
      cfg.pin_bl      = PB_PIN_LCD_BL;                          // GP13 (Slice 6, Channel B)
      cfg.invert      = false;
      cfg.freq        = 44100;
      cfg.pwm_channel = pwm_gpio_to_channel(PB_PIN_LCD_BL);     // Channel 1 (B) for GP13!
      _light.config(cfg);
      _panel.setLight(&_light);
    }

    setPanel(&_panel);
  }

  // Must be called after clk_peri is switched to clk_sys so SPI1 clock divider
  // is recalculated against the full clk_peri frequency (not 48 MHz USB clock).
  void applyClockConfig(uint32_t freqWriteHz = PICOBITS_LCD_FREQ) {
    auto cfg = _bus.config();
    cfg.freq_write = freqWriteHz;
    _bus.config(cfg);
  }
};
