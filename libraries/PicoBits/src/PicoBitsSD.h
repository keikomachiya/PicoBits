#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <SdFat.h>

// ============================================================================
// PicoBits SD Card Controller
// Automatically supports:
//   - PicoBits SDIO board (Pico / Pico 2): 4-bit PIO SDIO
//       DAT0=GP16, DAT1=GP17, DAT2=GP18, DAT3=GP19, CMD=GP20, CLK=GP21
//   - PicoBits v1 SPI board (Pico / Pico 2): Hardware SPI0
//       MISO=GP16, CS=GP17, SCK=GP18, MOSI=GP19
//
// Compile-time override macros (optional):
//   #define PICOBITS_FORCE_SDIO
//   #define PICOBITS_FORCE_SPI
// ============================================================================

// SDIO pinout (PicoBits v2 SDIO)
static constexpr uint8_t PB_PIN_SDIO_DAT0 = 16; // DAT0..3 = GP16..19
static constexpr uint8_t PB_PIN_SDIO_CMD  = 20;
static constexpr uint8_t PB_PIN_SDIO_CLK  = 21;

// SPI0 pinout (PicoBits v1 SPI)
static constexpr uint8_t PB_PIN_SD_MISO   = 16;
static constexpr uint8_t PB_PIN_SD_CS     = 17;
static constexpr uint8_t PB_PIN_SD_SCK    = 18;
static constexpr uint8_t PB_PIN_SD_MOSI   = 19;

enum PicoBitsSDMode : uint8_t {
  PB_SD_AUTO = 0,  // Try 4-bit SDIO first, fallback to SPI0
  PB_SD_SDIO = 1,  // Force 4-bit PIO SDIO
  PB_SD_SPI  = 2,  // Force Hardware SPI0
};

class PicoBitsSD {
 public:
  SdFs sd;

  bool begin(PicoBitsSDMode mode = PB_SD_AUTO, float sdioClkDiv = 0.0f) {
    end();

#if defined(PICOBITS_FORCE_SPI)
    mode = PB_SD_SPI;
#elif defined(PICOBITS_FORCE_SDIO)
    mode = PB_SD_SDIO;
#endif

    if (mode == PB_SD_AUTO || mode == PB_SD_SDIO) {
      if (tryBeginSDIO(sdioClkDiv)) {
        return true;
      }
      if (mode == PB_SD_SDIO) {
        return false;
      }
    }

    if (mode == PB_SD_AUTO || mode == PB_SD_SPI) {
      if (tryBeginSPI()) {
        return true;
      }
    }

    _activeMode = PB_SD_AUTO;
    _mounted = false;
    return false;
  }

  void end() {
    if (_mounted) {
      sd.end();
      _mounted = false;
    }
    _activeMode = PB_SD_AUTO;
    _sdClockMHz = 0.0f;
  }

  bool isMounted() const { return _mounted; }
  bool isSDIO()    const { return _mounted && _activeMode == PB_SD_SDIO; }
  bool isSPI()     const { return _mounted && _activeMode == PB_SD_SPI; }
  float clockMHz() const { return _sdClockMHz; }

  const char* modeName() const {
    if (!_mounted) return "Not Mounted";
    return (_activeMode == PB_SD_SDIO) ? "4-bit SDIO" : "SPI0";
  }

  static const char* boardName() {
#if defined(PICO_RP2350)
    return "Pico 2 (RP2350)";
#else
    return "Pico (RP2040)";
#endif
  }

  // Compute safe PIO clock divider so SDIO clock stays <= 50 MHz
  static float recommendedSdioClkDiv() {
    // PioSdio uses 4 PIO cycles per SD clock cycle: f_sd = F_CPU / (4 * clkDiv)
    float div = static_cast<float>(F_CPU) / (4.0f * 50000000.0f);
    if (div < 1.0f) div = 1.0f;
    return div;
  }

 private:
  bool _mounted = false;
  PicoBitsSDMode _activeMode = PB_SD_AUTO;
  float _sdClockMHz = 0.0f;

  bool tryBeginSDIO(float requestedClkDiv) {
    float div = (requestedClkDiv >= 1.0f) ? requestedClkDiv : recommendedSdioClkDiv();

    // Try fast speed first, then conservative fallback (div * 2)
    if (sd.begin(SdioConfig(PB_PIN_SDIO_CLK, PB_PIN_SDIO_CMD, PB_PIN_SDIO_DAT0, div))) {
      _mounted = true;
      _activeMode = PB_SD_SDIO;
      _sdClockMHz = (static_cast<float>(F_CPU) / (4.0f * div)) / 1000000.0f;
      return true;
    }

    float slowDiv = div * 2.0f;
    if (sd.begin(SdioConfig(PB_PIN_SDIO_CLK, PB_PIN_SDIO_CMD, PB_PIN_SDIO_DAT0, slowDiv))) {
      _mounted = true;
      _activeMode = PB_SD_SDIO;
      _sdClockMHz = (static_cast<float>(F_CPU) / (4.0f * slowDiv)) / 1000000.0f;
      return true;
    }
    return false;
  }

  bool tryBeginSPI() {
    SPI.setRX(PB_PIN_SD_MISO);
    SPI.setCS(PB_PIN_SD_CS);
    SPI.setSCK(PB_PIN_SD_SCK);
    SPI.setTX(PB_PIN_SD_MOSI);

    // Try 50 MHz (clamped to SPI0 max = F_CPU/2), then 25 MHz, then 12 MHz
    const uint32_t freqs[] = {50, 25, 12};
    for (uint32_t mhz : freqs) {
      if (sd.begin(SdSpiConfig(PB_PIN_SD_CS, DEDICATED_SPI, SD_SCK_MHZ(mhz), &SPI))) {
        _mounted = true;
        _activeMode = PB_SD_SPI;
        float maxSpi = (static_cast<float>(F_CPU) / 2.0f) / 1000000.0f;
        _sdClockMHz = (mhz < maxSpi) ? static_cast<float>(mhz) : maxSpi;
        return true;
      }
    }
    return false;
  }
};
