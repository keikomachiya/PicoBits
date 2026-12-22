#pragma once

#include <Arduino.h>
#include <JPEGDEC.h>
#include <hardware/gpio.h>
#include <hardware/pwm.h>
#include <hardware/sync.h>
#include "PicoBitsDisplay.h"
#include "PicoBitsSD.h"

// ============================================================================
// PicoBitsAVI: DMA Double-Buffered MJPEG + PCM Audio AVI Player
//
// Features:
//  - Works seamlessly across Pico (SPI / SDIO) and Pico 2 (SDIO)
//  - Supports playback from microSD (open) OR internal Flash/RAM (openMemory)
//  - Parses RIFF/AVI header automatically (FPS, width/height, PCM rate & bits)
//  - Supports both 8-bit unsigned PCM and 16-bit signed PCM audio on Core 1
//  - Configurable software audio gain (default 4.0x / +12 dB) + 12 mA GPIO drive
//  - Lock-free SPSC ring buffer between Core 0 (SD/Video) and Core 1 (Audio)
//  - LovyanGFX zero-copy SPI1 DMA double-buffering (RGB565_BIG_ENDIAN)
//  - Built-in FPS, SD read time, and JPEG+DMA decode time profiling
// ============================================================================

struct PicoBitsAVIStats {
  float    fps            = 0.0f;
  float    avgSdReadMs    = 0.0f;
  float    avgDecodeDmaMs = 0.0f;
  uint32_t totalFrames    = 0;
  uint32_t videoWidth     = 0;
  uint32_t videoHeight    = 0;
  float    targetFps      = 24.0f;
  uint32_t audioRate      = 0;
  uint16_t audioBits      = 0;
  uint16_t audioChannels  = 0;
};

class PicoBitsAVI {
 public:
  static constexpr size_t DMA_BUF_PIXELS   = 240 * 16; // 7.5 KB x 2 = 15 KB
  static constexpr size_t AUDIO_RING_SIZE  = 8192;     // Power of 2 (bytes)
  static constexpr size_t AUDIO_RING_MASK  = AUDIO_RING_SIZE - 1;
  static constexpr size_t DEFAULT_VBUF_CAP = 48 * 1024;

  PicoBitsAVI() = default;
  ~PicoBitsAVI() {
    close();
    if (_vbuf) {
      free(_vbuf);
      _vbuf = nullptr;
      _vbufCap = 0;
    }
  }

  // Adjust software audio gain (e.g. 1.0 = unity, 4.0 = +12 dB default, max 12.0).
  // Clamped with saturation so quiet videos play loud & clear on the 13mm speaker.
  void setAudioGain(float gain) {
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 12.0f) gain = 12.0f;
    _audioGainQ8 = static_cast<int32_t>(gain * 256.0f + 0.5f);
  }
  float audioGain() const { return static_cast<float>(_audioGainQ8) / 256.0f; }

  // Open an AVI file from SdFs (microSD).
  //   syncToFps: true  = normal playback synced to AVI framerate (+ audio)
  //              false = benchmark mode (max speed, audio disabled)
  bool open(LGFX_PicoBits& tft, PicoBitsSD& pbsd, const char* path,
            int speakerPin = 2, bool syncToFps = true, bool showHud = true) {
    close();
    _tft = &tft;
    _pbsd = &pbsd;
    _speakerPin = speakerPin;
    _syncToFps = syncToFps;
    _showHud = showHud;
    _memMode = false;
    _memData = nullptr;
    _memSize = 0;
    _memPos  = 0;
    _stats = PicoBitsAVIStats{};

    if (!pbsd.isMounted()) {
      Serial.println("[PicoBitsAVI] SD is not mounted.");
      return false;
    }

    _file = pbsd.sd.open(path, O_RDONLY);
    if (!_file) {
      Serial.printf("[PicoBitsAVI] Failed to open: %s\n", path);
      return false;
    }

    return finishOpen();
  }

  // Open an AVI stored directly in Flash (PROGMEM) or RAM (no SD card required!).
  bool openMemory(LGFX_PicoBits& tft, const uint8_t* aviData, size_t aviSize,
                  int speakerPin = -1, bool syncToFps = true, bool showHud = false) {
    close();
    if (!aviData || aviSize < 64) return false;
    _tft = &tft;
    _pbsd = nullptr;
    _speakerPin = speakerPin;
    _syncToFps = syncToFps;
    _showHud = showHud;
    _memMode = true;
    _memData = aviData;
    _memSize = aviSize;
    _memPos  = 0;
    _stats = PicoBitsAVIStats{};

    return finishOpen();
  }

  void close() {
    _playing = false;
    __dmb();
    if (_file) {
      _file.close();
    }
    _memMode = false;
    _memData = nullptr;
    _memSize = 0;
    _memPos  = 0;
    if (_speakerPin >= 0 && _pwmInitialized) {
      pwm_set_gpio_level(_speakerPin, 0);
      uint slice = pwm_gpio_to_slice_num(_speakerPin);
      pwm_set_enabled(slice, false);
      gpio_set_function(_speakerPin, GPIO_FUNC_SIO);
      gpio_set_dir(_speakerPin, GPIO_OUT);
      gpio_put(_speakerPin, 0);
      _pwmInitialized = false;
    }
  }

  bool isPlaying() const { return _playing; }
  const PicoBitsAVIStats& stats() const { return _stats; }

  // Call repeatedly in loop() (Core 0).
  // Returns true while playing, false when EOF or error is reached.
  bool update() {
    if (!_playing || !streamOpen()) return false;

    while (streamAvailable() >= 8) {
      char chunkId[4];
      uint32_t chunkSize = 0;
      if (streamRead(chunkId, 4) != 4 || streamRead(&chunkSize, 4) != 4) {
        close();
        return false;
      }

      // Stop if we reached idx1 (end of movi)
      if (memcmp(chunkId, "idx1", 4) == 0) {
        close();
        return false;
      }

      // Handle nested LIST (e.g. 'rec ') inside movi
      if (memcmp(chunkId, "LIST", 4) == 0) {
        char listType[4];
        if (streamRead(listType, 4) != 4) {
          close();
          return false;
        }
        if (memcmp(listType, "rec ", 4) != 0) {
          uint32_t skip = (chunkSize >= 4) ? (chunkSize - 4) : 0;
          if (chunkSize & 1) skip++;
          streamSeekCur(skip);
        }
        continue;
      }

      const bool hasPad = (chunkSize & 1) != 0;

      // Video frame chunk ("00dc" or "00db")
      if (memcmp(chunkId, "00dc", 4) == 0 || memcmp(chunkId, "00db", 4) == 0) {
        if (chunkSize == 0) {
          continue;
        }

        uint8_t* framePtr = nullptr;
        uint64_t t0 = time_us_64();
        if (_memMode) {
          // Zero-copy directly from Flash/RAM!
          if (streamAvailable() < chunkSize) {
            close();
            return false;
          }
          framePtr = const_cast<uint8_t*>(_memData + _memPos);
          streamSeekCur(chunkSize + (hasPad ? 1 : 0));
        } else {
          if (!ensureVBuf(chunkSize)) {
            streamSeekCur(chunkSize + (hasPad ? 1 : 0));
            continue;
          }
          int n = streamRead(_vbuf, chunkSize);
          if (hasPad) {
            uint8_t pad;
            streamRead(&pad, 1);
          }
          if (n != static_cast<int>(chunkSize)) {
            close();
            return false;
          }
          framePtr = _vbuf;
        }
        uint64_t t1 = time_us_64();

        // Frame pacing in synced mode
        if (_syncToFps && _usPerFrame > 0) {
          uint64_t now = time_us_64();
          if (now < _nextFrameDueUs) {
            busy_wait_us(_nextFrameDueUs - now);
          }
          _nextFrameDueUs += _usPerFrame;
          // Prevent runaway catch-up if we fell behind by > 2 frames
          uint64_t after = time_us_64();
          if (after > _nextFrameDueUs + _usPerFrame * 2) {
            _nextFrameDueUs = after;
          }
        }

        uint64_t t2 = time_us_64();
        decodeAndDrawFrame(framePtr, chunkSize);
        uint64_t t3 = time_us_64();

        _stats.totalFrames++;
        _fpsWindowFrames++;
        _sdAccumUs  += (t1 - t0);
        _decAccumUs += (t3 - t2);

        uint64_t elapsed = t3 - _fpsWindowStartUs;
        if (elapsed >= 500000ULL) { // Update stats every 0.5 sec
          _stats.fps            = (_fpsWindowFrames * 1000000.0f) / static_cast<float>(elapsed);
          _stats.avgSdReadMs    = (_sdAccumUs / 1000.0f) / static_cast<float>(_fpsWindowFrames);
          _stats.avgDecodeDmaMs = (_decAccumUs / 1000.0f) / static_cast<float>(_fpsWindowFrames);
          _fpsWindowStartUs     = t3;
          _fpsWindowFrames      = 0;
          _sdAccumUs            = 0;
          _decAccumUs           = 0;
        }

        if (_showHud) {
          drawHud();
        }
        return true; // Yield after each rendered frame
      }

      // Audio PCM chunk ("01wb")
      if (memcmp(chunkId, "01wb", 4) == 0) {
        if (_hasAudio && _syncToFps && _speakerPin >= 0 && chunkSize > 0) {
          uint8_t tmp[512];
          uint32_t remain = chunkSize;
          while (remain > 0 && _playing) {
            uint32_t take = (remain > sizeof(tmp)) ? sizeof(tmp) : remain;
            int n = streamRead(tmp, take);
            if (n <= 0) {
              close();
              return false;
            }
            pushAudioBytes(tmp, static_cast<size_t>(n));
            remain -= static_cast<uint32_t>(n);
          }
          if (hasPad) {
            uint8_t pad;
            streamRead(&pad, 1);
          }
        } else {
          streamSeekCur(chunkSize + (hasPad ? 1 : 0));
        }
        continue;
      }

      // Skip any other chunk (JUNK, etc.)
      streamSeekCur(chunkSize + (hasPad ? 1 : 0));
    }

    close();
    return false;
  }

  // Call repeatedly in loop1() (Core 1) for smooth PWM audio playback.
  void updateAudio() {
    if (!_playing || !_hasAudio || !_syncToFps || _speakerPin < 0) {
      delayMicroseconds(500);
      return;
    }

    const uint32_t bytesPerSample = (_stats.audioBits == 16) ? 2 : 1;
    const uint32_t frameBytes = bytesPerSample * (_stats.audioChannels ? _stats.audioChannels : 1);
    const uint64_t samplePeriodUs = (_stats.audioRate > 0) ? (1000000ULL / _stats.audioRate) : 125ULL;

    if (audioAvailable() < frameBytes) {
      _audioNextSampleUs = 0;
      delayMicroseconds(100);
      return;
    }

    uint64_t now = time_us_64();
    if (_audioNextSampleUs == 0 || now > _audioNextSampleUs + samplePeriodUs * 8) {
      _audioNextSampleUs = now;
    }

    while (_playing && audioAvailable() >= frameBytes) {
      now = time_us_64();
      if (now < _audioNextSampleUs) {
        busy_wait_us(_audioNextSampleUs - now);
      }
      _audioNextSampleUs += samplePeriodUs;

      int32_t sample = 0; // Signed 16-bit range [-32768, 32767]
      if (_stats.audioBits == 16) {
        uint8_t lo = popAudioByte();
        uint8_t hi = popAudioByte();
        if (_stats.audioChannels == 2) {
          popAudioByte(); popAudioByte(); // Drop R channel for mono speaker
        }
        sample = static_cast<int16_t>(static_cast<uint16_t>(lo) | (static_cast<uint16_t>(hi) << 8));
      } else {
        uint8_t u8 = popAudioByte();
        if (_stats.audioChannels == 2) {
          popAudioByte();
        }
        sample = (static_cast<int32_t>(u8) - 128) << 8;
      }

      // Apply Q8 gain with saturation clamping to [-32768, 32767]
      int32_t amplified = (sample * _audioGainQ8) >> 8;
      if (amplified > 32767) amplified = 32767;
      else if (amplified < -32768) amplified = -32768;

      uint16_t pwmLevel = static_cast<uint16_t>((amplified + 32768) >> 6); // 0..1023
      pwm_set_gpio_level(_speakerPin, pwmLevel);
    }
  }

 private:
  LGFX_PicoBits*   _tft  = nullptr;
  PicoBitsSD*      _pbsd = nullptr;
  FsFile           _file;
  JPEGDEC          _jpeg;
  PicoBitsAVIStats _stats;

  // Memory stream state (for openMemory)
  bool             _memMode = false;
  const uint8_t*   _memData = nullptr;
  size_t           _memSize = 0;
  size_t           _memPos  = 0;

  uint8_t*         _vbuf     = nullptr;
  size_t           _vbufCap  = 0;
  uint16_t         _dmaBuf[2][DMA_BUF_PIXELS];
  uint8_t          _dmaSel     = 0;
  bool             _windowOpen = false;
  uint32_t         _winW       = 0;

  uint8_t          _audioRing[AUDIO_RING_SIZE];
  volatile uint32_t _audioHead = 0;
  volatile uint32_t _audioTail = 0;
  volatile int32_t  _audioGainQ8 = 4 * 256; // Default 4.0x (+12 dB) for crisp speaker output

  int              _speakerPin     = 2;
  bool             _pwmInitialized = false;
  volatile bool    _playing        = false;
  bool             _hasAudio       = false;
  bool             _syncToFps      = true;
  bool             _showHud        = true;
  uint64_t         _usPerFrame     = 41666;
  uint64_t         _nextFrameDueUs = 0;
  uint64_t         _audioNextSampleUs = 0;

  uint64_t         _fpsWindowStartUs = 0;
  uint32_t         _fpsWindowFrames  = 0;
  uint64_t         _sdAccumUs        = 0;
  uint64_t         _decAccumUs       = 0;

  static inline PicoBitsAVI* _activeInstance = nullptr;

  // Unified stream helpers (SD FsFile or Flash memory)
  bool streamOpen() const { return _memMode ? (_memData != nullptr) : static_cast<bool>(_file); }
  uint32_t streamAvailable() {
    if (_memMode) return (_memPos < _memSize) ? static_cast<uint32_t>(_memSize - _memPos) : 0;
    return static_cast<uint32_t>(_file.available());
  }
  uint32_t streamPos() {
    return _memMode ? static_cast<uint32_t>(_memPos) : static_cast<uint32_t>(_file.curPosition());
  }
  int streamRead(void* dst, size_t len) {
    if (_memMode) {
      size_t avail = (_memPos < _memSize) ? (_memSize - _memPos) : 0;
      size_t n = (len < avail) ? len : avail;
      if (n > 0) {
        memcpy(dst, _memData + _memPos, n);
        _memPos += n;
      }
      return static_cast<int>(n);
    }
    return _file.read(dst, len);
  }
  void streamSeekCur(int32_t off) {
    if (_memMode) {
      int64_t next = static_cast<int64_t>(_memPos) + off;
      if (next < 0) next = 0;
      if (next > static_cast<int64_t>(_memSize)) next = static_cast<int64_t>(_memSize);
      _memPos = static_cast<size_t>(next);
    } else {
      _file.seekCur(off);
    }
  }
  void streamSeekSet(uint32_t pos) {
    if (_memMode) {
      _memPos = (pos <= _memSize) ? pos : _memSize;
    } else {
      _file.seekSet(pos);
    }
  }

  bool finishOpen() {
    if (!parseHeader()) {
      close();
      return false;
    }

    if (!_memMode && !_vbuf) {
      _vbuf = static_cast<uint8_t*>(malloc(DEFAULT_VBUF_CAP));
      if (!_vbuf) {
        Serial.println("[PicoBitsAVI] Failed to allocate video buffer!");
        close();
        return false;
      }
      _vbufCap = DEFAULT_VBUF_CAP;
    }

    _audioHead = 0;
    _audioTail = 0;
    _playing = true;
    _hasAudio = (_stats.audioRate > 0) && (_stats.audioBits == 8 || _stats.audioBits == 16);

    if (_hasAudio && _syncToFps && _speakerPin >= 0) {
      initAudioPWM(_speakerPin);
    }

    _fpsWindowStartUs = time_us_64();
    _nextFrameDueUs   = _fpsWindowStartUs;
    _fpsWindowFrames  = 0;
    _sdAccumUs        = 0;
    _decAccumUs       = 0;
    return true;
  }

  bool ensureVBuf(size_t needed) {
    if (needed <= _vbufCap) return true;
    size_t newCap = ((needed + 4095) / 4096) * 4096;
    uint8_t* p = static_cast<uint8_t*>(realloc(_vbuf, newCap));
    if (!p) {
      Serial.printf("[PicoBitsAVI] Frame too large (%u bytes)!\n", static_cast<unsigned>(needed));
      return false;
    }
    _vbuf = p;
    _vbufCap = newCap;
    return true;
  }

  void initAudioPWM(int pin) {
    gpio_set_function(pin, GPIO_FUNC_PWM);
    gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_slew_rate(pin, GPIO_SLEW_RATE_FAST);
    uint slice = pwm_gpio_to_slice_num(pin);
    pwm_config cfg = pwm_get_default_config();
    // 10-bit resolution (wrap=1023) @ ~64 kHz carrier
    float clkdiv = static_cast<float>(F_CPU) / (1024.0f * 64000.0f);
    if (clkdiv < 1.0f) clkdiv = 1.0f;
    pwm_config_set_clkdiv(&cfg, clkdiv);
    pwm_config_set_wrap(&cfg, 1023);
    pwm_init(slice, &cfg, true);
    pwm_set_gpio_level(pin, 512);
    _pwmInitialized = true;
  }

  inline uint32_t audioAvailable() const {
    uint32_t h = _audioHead;
    __dmb();
    return h - _audioTail;
  }

  inline uint32_t audioFree() const {
    uint32_t t = _audioTail;
    __dmb();
    return AUDIO_RING_SIZE - (_audioHead - t);
  }

  void pushAudioBytes(const uint8_t* data, size_t len) {
    size_t offset = 0;
    while (offset < len && _playing) {
      uint32_t freeBytes = audioFree();
      if (freeBytes == 0) {
        delayMicroseconds(100);
        continue;
      }
      uint32_t n = (len - offset < freeBytes) ? (len - offset) : freeBytes;
      uint32_t head = _audioHead;
      for (uint32_t i = 0; i < n; i++) {
        _audioRing[(head + i) & AUDIO_RING_MASK] = data[offset + i];
      }
      __dmb();
      _audioHead = head + n;
      offset += n;
    }
  }

  inline uint8_t popAudioByte() {
    uint32_t tail = _audioTail;
    uint8_t b = _audioRing[tail & AUDIO_RING_MASK];
    __dmb();
    _audioTail = tail + 1;
    return b;
  }

  // Neutralize RGB565 5-6-5 green bias on near-black / achromatic grays (runs out of SRAM with 32-bit fast path):
  static void __attribute__((section(".time_critical.pbavi")))
  copyAndNeutralizeGray565BE(uint16_t* __restrict dst, const uint16_t* __restrict src,
                             int x0, int y0, int w, int h) {
    for (int r = 0; r < h; r++) {
      const int y = y0 + r;
      const uint16_t* sRow = src + r * w;
      uint16_t* dRow = dst + r * w;
      int c = 0;
      // 32-bit 2-pixel fast path when aligned and neither pixel has green odd LSB (0x2000) or 0x4000
      if ((((uintptr_t)sRow | (uintptr_t)dRow) & 3u) == 0) {
        for (; c + 1 < w; c += 2) {
          uint32_t w32 = *reinterpret_cast<const uint32_t*>(sRow + c);
          if (((w32 & 0x20002000u) == 0) &&
              ((w32 & 0x0000FFFFu) != 0x00004000u) &&
              ((w32 & 0xFFFF0000u) != 0x40000000u)) {
            *reinterpret_cast<uint32_t*>(dRow + c) = w32;
            continue;
          }
          for (int k = 0; k < 2; k++) {
            int cx = c + k;
            uint16_t sw = sRow[cx];
            if (sw == 0x2000 || sw == 0x4000) {
              dRow[cx] = 0x0000;
            } else if ((sw & 0x2000) && sw != 0xFFFF) {
              uint16_t u = __builtin_bswap16(sw);
              uint16_t b5 = u & 0x1F;
              if ((u >> 11) == b5 && ((u >> 6) & 0x1F) == b5) {
                dRow[cx] = (((x0 + cx) ^ y) & 1) ? __builtin_bswap16(static_cast<uint16_t>(u + 0x0821))
                                                 : static_cast<uint16_t>(sw & ~0x2000);
              } else {
                dRow[cx] = sw;
              }
            } else {
              dRow[cx] = sw;
            }
          }
        }
      }
      for (; c < w; c++) {
        uint16_t sw = sRow[c];
        if (sw == 0x2000 || sw == 0x4000) {
          dRow[c] = 0x0000;
        } else if ((sw & 0x2000) && sw != 0xFFFF) {
          uint16_t u = __builtin_bswap16(sw);
          uint16_t b5 = u & 0x1F;
          if ((u >> 11) == b5 && ((u >> 6) & 0x1F) == b5) {
            dRow[c] = (((x0 + c) ^ y) & 1) ? __builtin_bswap16(static_cast<uint16_t>(u + 0x0821))
                                            : static_cast<uint16_t>(sw & ~0x2000);
          } else {
            dRow[c] = sw;
          }
        } else {
          dRow[c] = sw;
        }
      }
    }
  }

  static int jpegDrawCallback(JPEGDRAW* pDraw) {
    PicoBitsAVI* self = _activeInstance;
    if (!self || !self->_tft) return 0;

    size_t pixels = static_cast<size_t>(pDraw->iWidth) * static_cast<size_t>(pDraw->iHeight);
    if (pixels <= DMA_BUF_PIXELS) {
      uint16_t* dst = self->_dmaBuf[self->_dmaSel];
      copyAndNeutralizeGray565BE(dst, pDraw->pPixels, pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight);
      if (self->_windowOpen && pDraw->x == 0 && static_cast<uint32_t>(pDraw->iWidth) == self->_winW) {
        self->_tft->writePixelsDMA(reinterpret_cast<const lgfx::swap565_t*>(dst), pixels);
      } else {
        self->_windowOpen = false;
        self->_tft->pushImageDMA(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                                 reinterpret_cast<const lgfx::swap565_t*>(dst));
      }
      self->_dmaSel ^= 1;
    } else {
      self->_windowOpen = false;
      self->_tft->pushImage(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                            reinterpret_cast<const lgfx::swap565_t*>(pDraw->pPixels));
    }
    return 1;
  }

  void decodeAndDrawFrame(uint8_t* jpgData, size_t jpgSize) {
    _activeInstance = this;
    if (_jpeg.openRAM(jpgData, static_cast<int>(jpgSize), jpegDrawCallback)) {
      _jpeg.setPixelType(RGB565_BIG_ENDIAN);
      _jpeg.setMaxOutputSize(DMA_BUF_PIXELS / 64);
      int jw = _jpeg.getWidth();
      int jh = _jpeg.getHeight();
      _tft->startWrite();
      if (jw > 0 && jh > 0 && (jw % 16 == 0)) {
        _winW = static_cast<uint32_t>(jw);
        _windowOpen = true;
        _tft->setAddrWindow(0, 0, jw, jh);
      } else {
        _windowOpen = false;
      }
      _jpeg.decode(0, 0, 0);
      _tft->waitDMA();
      _tft->endWrite();
      _windowOpen = false;
      _jpeg.close();
    }
  }

  void drawHud() {
    char line[48];
    const char* src = _memMode ? "FLASH" : ((_pbsd && _pbsd->isSDIO()) ? "SDIO" : "SPI");
    snprintf(line, sizeof(line), "%s %.1fFPS (SD:%.1fms)",
             src, _stats.fps, _stats.avgSdReadMs);
    _tft->setTextDatum(TL_DATUM);
    _tft->setTextColor(TFT_YELLOW, TFT_BLACK);
    _tft->setFont(&fonts::Font0);
    _tft->setTextSize(1);
    _tft->drawString(line, 2, 2);
  }

  bool parseHeader() {
    char riff[12];
    if (streamRead(riff, 12) != 12 ||
        memcmp(riff, "RIFF", 4) != 0 ||
        memcmp(riff + 8, "AVI ", 4) != 0) {
      Serial.println("[PicoBitsAVI] Not a valid RIFF AVI file.");
      return false;
    }

    while (streamAvailable() >= 8) {
      char id[4];
      uint32_t sz = 0;
      if (streamRead(id, 4) != 4 || streamRead(&sz, 4) != 4) return false;

      if (memcmp(id, "LIST", 4) == 0) {
        char listType[4];
        if (streamRead(listType, 4) != 4) return false;
        uint32_t listEnd = streamPos() + sz - 4;

        if (memcmp(listType, "movi", 4) == 0) {
          return true; // Stream pointer is now right at the first movi chunk!
        }

        if (memcmp(listType, "hdrl", 4) == 0) {
          parseHdrl(listEnd);
        }
        streamSeekSet(listEnd + (sz & 1));
      } else {
        streamSeekCur(sz + (sz & 1));
      }
    }
    return false;
  }

  void parseHdrl(uint32_t hdrlEnd) {
    bool inAudioStrl = false;
    while (streamPos() + 8 <= hdrlEnd) {
      char id[4];
      uint32_t sz = 0;
      if (streamRead(id, 4) != 4 || streamRead(&sz, 4) != 4) return;
      uint32_t nextPos = streamPos() + sz + (sz & 1);

      if (memcmp(id, "avih", 4) == 0 && sz >= 40) {
        uint32_t avih[10];
        if (streamRead(avih, sizeof(avih)) == sizeof(avih)) {
          _usPerFrame = avih[0];
          if (_usPerFrame > 0) {
            _stats.targetFps = 1000000.0f / static_cast<float>(_usPerFrame);
          }
          _stats.videoWidth  = avih[8];
          _stats.videoHeight = avih[9];
        }
      } else if (memcmp(id, "LIST", 4) == 0 && sz >= 4) {
        char ltype[4];
        if (streamRead(ltype, 4) == 4 && memcmp(ltype, "strl", 4) == 0) {
          inAudioStrl = false;
          parseStrl(nextPos, inAudioStrl);
        }
      }
      streamSeekSet(nextPos);
    }
  }

  void parseStrl(uint32_t strlEnd, bool& inAudioStrl) {
    while (streamPos() + 8 <= strlEnd) {
      char id[4];
      uint32_t sz = 0;
      if (streamRead(id, 4) != 4 || streamRead(&sz, 4) != 4) return;
      uint32_t nextPos = streamPos() + sz + (sz & 1);

      if (memcmp(id, "strh", 4) == 0 && sz >= 4) {
        char fccType[4];
        if (streamRead(fccType, 4) == 4) {
          inAudioStrl = (memcmp(fccType, "auds", 4) == 0);
        }
      } else if (memcmp(id, "strf", 4) == 0 && inAudioStrl && sz >= 16) {
        uint8_t wf[16];
        if (streamRead(wf, 16) == 16) {
          uint16_t fmtTag = wf[0] | (wf[1] << 8);
          uint16_t chs    = wf[2] | (wf[3] << 8);
          uint32_t rate   = wf[4] | (wf[5] << 8) | (wf[6] << 16) | (wf[7] << 24);
          uint16_t bps    = wf[14] | (wf[15] << 8);
          if (fmtTag == 1) { // PCM
            _stats.audioChannels = chs;
            _stats.audioRate     = rate;
            _stats.audioBits     = bps;
          }
        }
      }
      streamSeekSet(nextPos);
    }
  }
};
