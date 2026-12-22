#pragma once

#if !defined(ARDUINO_ARCH_RP2040)
#error "PicoBits library requires Raspberry Pi Pico (RP2040) or Pico 2 (RP2350)."
#endif

#include <Arduino.h>
#include "PicoBitsDisplay.h"
#include "PicoBitsSD.h"

// ============================================================================
// PicoBits Pin Definitions (Common to v1 SPI, v2 SDIO, and Pico 2)
// ============================================================================
static constexpr uint8_t PB_PIN_UART_TX    = 0;
static constexpr uint8_t PB_PIN_UART_RX    = 1;
static constexpr uint8_t PB_PIN_SPEAKER    = 2;
static constexpr uint8_t PB_PIN_JOY_CENTER = 3;
static constexpr uint8_t PB_PIN_JOY_UP     = 4;
static constexpr uint8_t PB_PIN_JOY_RIGHT  = 5;
static constexpr uint8_t PB_PIN_JOY_LEFT   = 6;
static constexpr uint8_t PB_PIN_JOY_DOWN   = 7;
static constexpr uint8_t PB_PIN_BTN_A      = 14;
static constexpr uint8_t PB_PIN_BTN_B      = 15;
static constexpr uint8_t PB_PIN_IO         = 22;
static constexpr uint8_t PB_PIN_TEMP       = 26; // ADC0: MCP9700
static constexpr uint8_t PB_PIN_LIGHT      = 27; // ADC1: ALS-PT19
static constexpr uint8_t PB_PIN_ADC2       = 28; // ADC2: Expansion J1

// ============================================================================
// Button Bitmask Flags
// ============================================================================
enum PicoBitsButton : uint8_t {
  PB_BTN_UP     = 1 << 0,
  PB_BTN_DOWN   = 1 << 1,
  PB_BTN_LEFT   = 1 << 2,
  PB_BTN_RIGHT  = 1 << 3,
  PB_BTN_CENTER = 1 << 4,
  PB_BTN_A      = 1 << 5,
  PB_BTN_B      = 1 << 6,
};

// ============================================================================
// Main PicoBits Board Controller
// ============================================================================
class PicoBits {
 public:
  LGFX_PicoBits tft;
  PicoBitsSD    storage;
  SdFs&         sd = storage.sd;

  // Initialize display, buttons, ADC, and speaker.
  //   rotation:   0..3 (default 1, matching all PicoBits sample sketches)
  //   brightness: 0..255 (default 255)
  void begin(uint8_t rotation = 1, uint8_t brightness = 255) {
    pinMode(PB_PIN_JOY_UP,     INPUT_PULLUP);
    pinMode(PB_PIN_JOY_DOWN,   INPUT_PULLUP);
    pinMode(PB_PIN_JOY_LEFT,   INPUT_PULLUP);
    pinMode(PB_PIN_JOY_RIGHT,  INPUT_PULLUP);
    pinMode(PB_PIN_JOY_CENTER, INPUT_PULLUP);
    pinMode(PB_PIN_BTN_A,      INPUT_PULLUP);
    pinMode(PB_PIN_BTN_B,      INPUT_PULLUP);

    pinMode(PB_PIN_TEMP,  INPUT);
    pinMode(PB_PIN_LIGHT, INPUT);
    analogReadResolution(12);

    // Unlock clk_peri from 48 MHz (PLL_USB) to clk_sys so Hardware SPI1 (LCD)
    // and SPI0 (SD) can run at full speed (50–75 MHz instead of 24 MHz cap).
    uint32_t sysHz = clock_get_hz(clk_sys);
    clock_configure_undivided(clk_peri, 0,
                              CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS,
                              sysHz);
    tft.applyClockConfig();

    tft.init();
    tft.setRotation(rotation);
    tft.setBrightness(brightness);
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);

    update();
  }

  // Initialize SD card (default: auto-detect 4-bit SDIO vs SPI0)
  bool beginSD(PicoBitsSDMode mode = PB_SD_AUTO, float sdioClkDiv = 0.0f) {
    return storage.begin(mode, sdioClkDiv);
  }

  // Poll all buttons (call once per loop() for edge detection)
  void update() {
    _prevBtns = _curBtns;
    uint8_t state = 0;
    if (digitalRead(PB_PIN_JOY_UP)     == LOW) state |= PB_BTN_UP;
    if (digitalRead(PB_PIN_JOY_DOWN)   == LOW) state |= PB_BTN_DOWN;
    if (digitalRead(PB_PIN_JOY_LEFT)   == LOW) state |= PB_BTN_LEFT;
    if (digitalRead(PB_PIN_JOY_RIGHT)  == LOW) state |= PB_BTN_RIGHT;
    if (digitalRead(PB_PIN_JOY_CENTER) == LOW) state |= PB_BTN_CENTER;
    if (digitalRead(PB_PIN_BTN_A)      == LOW) state |= PB_BTN_A;
    if (digitalRead(PB_PIN_BTN_B)      == LOW) state |= PB_BTN_B;
    _curBtns = state;
  }

  // Current button state (true while held)
  bool isPressed(PicoBitsButton btn)  const { return (_curBtns & btn) != 0; }
  bool wasPressed(PicoBitsButton btn) const { return ((_curBtns & ~_prevBtns) & btn) != 0; }
  bool wasReleased(PicoBitsButton btn)const { return ((~_curBtns & _prevBtns) & btn) != 0; }

  bool joyUp()     const { return isPressed(PB_BTN_UP); }
  bool joyDown()   const { return isPressed(PB_BTN_DOWN); }
  bool joyLeft()   const { return isPressed(PB_BTN_LEFT); }
  bool joyRight()  const { return isPressed(PB_BTN_RIGHT); }
  bool joyCenter() const { return isPressed(PB_BTN_CENTER); }
  bool btnA()      const { return isPressed(PB_BTN_A); }
  bool btnB()      const { return isPressed(PB_BTN_B); }

  // Backlight brightness (0..255)
  void setBrightness(uint8_t brightness) { tft.setBrightness(brightness); }

  // Simple speaker tone helpers
  void tone(unsigned int freqHz, unsigned long durationMs = 0) {
    if (durationMs > 0) {
      ::tone(PB_PIN_SPEAKER, freqHz, durationMs);
    } else {
      ::tone(PB_PIN_SPEAKER, freqHz);
    }
  }
  void noTone() { ::noTone(PB_PIN_SPEAKER); }

  // Onboard sensors
  // MCP9700 on GP26 (500 mV at 0 C, 10 mV/C)
  float readTempC() const {
    int raw = analogRead(PB_PIN_TEMP);
    float mV = (static_cast<float>(raw) * 3300.0f) / 4095.0f;
    return (mV - 500.0f) / 10.0f;
  }

  // ALS-PT19 visible ambient light sensor on GP27 (0..4095)
  // Note: ALS-PT19 matches human photopic response (~390-700 nm); it is NOT a dedicated UV sensor.
  int readLight() const {
    return analogRead(PB_PIN_LIGHT);
  }

  // ALS-PT19 output voltage in volts (0.0 .. ~3.3 V)
  float readLightVoltage() const {
    int raw = analogRead(PB_PIN_LIGHT);
    return (static_cast<float>(raw) * 3.3f) / 4096.0f;
  }

  // Backward-compatible relative brightness index (voltage / 0.1 V, 0..33).
  // Kept for compatibility only; ALS-PT19 does NOT measure true UV index.
  float readUVIndex() const {
    return readLightVoltage() / 0.1f;
  }

  static const char* boardName() { return PicoBitsSD::boardName(); }
  const char* sdModeName() const { return storage.modeName(); }

 private:
  uint8_t _curBtns  = 0;
  uint8_t _prevBtns = 0;
};

// Convenience global instance (header-only inline variable, C++17)
inline PicoBits pb;
inline LGFX_PicoBits& tft = pb.tft;
