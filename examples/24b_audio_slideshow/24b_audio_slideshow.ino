/**************************************************************************
 * 24b_audio_slideshow for PicoBits（音声同期ループ写真スライドショー）
 *
 * SD カード内の /photos/（またはルート /）に保存された JPEG 画像（*.jpg）を
 * 自動スキャンし、同名の WAV ファイル（例：01.jpg と 01.wav）がある場合は
 * Core 1 の高音質 11-bit ΔΣ PWM で音声をストリーミング再生しながら表示します。
 *
 * 音声の再生が終わると自動で次のスライドへ進み、最後のスライドが終わると
 * 最初へ戻ってループ再生し続けます（.wav がない写真は 3.5 秒間隔で自動送り）。
 *
 * 操作:
 *   ・十字キー 右 / 左 ：次のスライド / 前のスライドへスキップ
 *   ・十字キー 上 / 下 ：音量調整（0%〜200%）
 *   ・A ボタン         ：一時停止 / 再開（音声と自動送りの両方を制御）
 *   ・B ボタン         ：最上部の情報バー表示 ON / OFF（下部字幕を隠さない設計）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <JPEGDEC.h>
#include "hardware/pwm.h"

static constexpr int MAX_PHOTOS = 64;
static constexpr size_t DMA_PIXELS = 240 * 16;
static constexpr int TOP_BAR_H = 18;
static constexpr unsigned long SLIDE_INTERVAL_MS = 3500;
static constexpr unsigned long POST_AUDIO_GAP_MS = 300;

// --- 11-bit PWM ΔΣ オーディオ設定（Core 1）---
static constexpr uint32_t RING_SIZE = 32768; // 32 KB リングバッファ
static constexpr uint32_t RING_MASK = RING_SIZE - 1;
static constexpr uint16_t PWM_WRAP  = 2047;  // 11-bit PWM (~122.1 kHz @ 250MHz)

struct WavInfo {
  uint32_t sampleRate;
  uint16_t channels;
  uint16_t bitsPerSample;
  uint32_t dataOffset;
  uint32_t dataSize;
};

String photoPaths[MAX_PHOTOS];
int numPhotos = 0;
int curIdx = 0;
bool autoPlay = true;
bool showHud  = false; // 音声付きスライドでは画面を邪魔しないよう初期 OFF
bool curHasWav = false;
unsigned long lastSlideMs = 0;
unsigned long audioEndedMs = 0;
unsigned long osdUntilMs = 0;

// JPEG デコーダ関連
JPEGDEC jpeg;
FsFile jpgFile;
uint16_t dmaBuf[2][DMA_PIXELS];
uint8_t dmaSel = 0;
uint16_t topStrip[240 * TOP_BAR_H]; // 上部 18px 退避（HUD/OSD 消去時の瞬時復元用）

// WAV ストリーミング関連（Core 0 <-> Core 1 共有）
FsFile wavFile;
WavInfo wavInfo = { 22050, 1, 16, 44, 0 };
uint8_t ringBuf[RING_SIZE];
volatile uint32_t ringHead = 0;
volatile uint32_t ringTail = 0;
volatile bool isPlaying = false;
volatile bool isPaused  = false;
volatile bool fileEof   = false;
uint32_t dataBytesRead  = 0;
volatile uint32_t halfPeriodQ16 = (22UL << 16) + 44286UL;
volatile uint16_t wavBits = 16;
volatile uint16_t wavCh   = 1;
volatile uint16_t volGainQ8 = 336; // デフォルト 130%

int volLevelIdx = 5; // 0..7
const uint16_t VOL_STEPS_Q8[8] = { 0, 64, 128, 192, 256, 336, 420, 512 };
const int      VOL_PCT[8]      = { 0, 25, 50, 75, 100, 130, 165, 200 };

// --- JPEGDEC コールバック ---
void* myOpen(const char* filename, int32_t* size) {
  jpgFile = pb.sd.open(filename, O_RDONLY);
  if (!jpgFile) return nullptr;
  *size = static_cast<int32_t>(jpgFile.size());
  return &jpgFile;
}
void myClose(void*) { if (jpgFile) jpgFile.close(); }
int32_t myRead(JPEGFILE*, uint8_t* buffer, int32_t length) {
  return jpgFile ? jpgFile.read(buffer, length) : 0;
}
int32_t mySeek(JPEGFILE*, int32_t position) {
  return (jpgFile && jpgFile.seekSet(position)) ? 1 : 0;
}

static inline void copyAndNeutralizeGray565BE(uint16_t* dst, const uint16_t* src,
                                              int x0, int y0, int w, int h) {
  for (int r = 0; r < h; r++) {
    const int y = y0 + r;
    const uint16_t* sRow = src + r * w;
    uint16_t* dRow = dst + r * w;
    for (int c = 0; c < w; c++) {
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

int JPEGDraw(JPEGDRAW* pDraw) {
  if (pDraw->y < TOP_BAR_H && pDraw->x < 240) {
    int yEnd = min(TOP_BAR_H, pDraw->y + pDraw->iHeight);
    int xEnd = min(240, pDraw->x + pDraw->iWidth);
    int copyW = xEnd - pDraw->x;
    if (copyW > 0) {
      for (int y = max(0, pDraw->y); y < yEnd; y++) {
        const uint16_t* src = pDraw->pPixels + (y - pDraw->y) * pDraw->iWidth;
        copyAndNeutralizeGray565BE(&topStrip[y * 240 + pDraw->x], src, pDraw->x, y, copyW, 1);
      }
    }
  }

  size_t pixels = (size_t)pDraw->iWidth * (size_t)pDraw->iHeight;
  if (pixels <= DMA_PIXELS) {
    copyAndNeutralizeGray565BE(dmaBuf[dmaSel], pDraw->pPixels, pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight);
    tft.pushImageDMA(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                     reinterpret_cast<const lgfx::swap565_t*>(dmaBuf[dmaSel]));
    dmaSel ^= 1;
  } else {
    tft.pushImage(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                  reinterpret_cast<const lgfx::swap565_t*>(pDraw->pPixels));
  }
  return 1;
}

// --- ファイルスキャン＆WAV パス解決 ---
bool isJpegName(const char* name) {
  if (name[0] == '.') return false;
  size_t len = strlen(name);
  if (len < 4) return false;
  auto endsWithCI = [&](const char* suffix) {
    size_t slen = strlen(suffix);
    if (len < slen) return false;
    const char* p = name + len - slen;
    for (size_t i = 0; i < slen; i++) {
      char a = p[i], b = suffix[i];
      if (a >= 'A' && a <= 'Z') a += 32;
      if (a != b) return false;
    }
    return true;
  };
  return endsWithCI(".jpg") || endsWithCI(".jpeg");
}

String findMatchingWav(const String& jpgPath) {
  int dot = jpgPath.lastIndexOf('.');
  if (dot < 0) return "";
  String stem = jpgPath.substring(0, dot);
  String p1 = stem + ".wav";
  if (pb.sd.exists(p1.c_str())) return p1;
  String p2 = stem + ".WAV";
  if (pb.sd.exists(p2.c_str())) return p2;
  return "";
}

void scanFolder(const char* dirPath) {
  FsFile dir = pb.sd.open(dirPath);
  if (!dir || !dir.isDir()) return;
  FsFile entry;
  char name[96];
  while (entry.openNext(&dir, O_RDONLY) && numPhotos < MAX_PHOTOS) {
    if (!entry.isDir()) {
      entry.getName(name, sizeof(name));
      if (isJpegName(name)) {
        String prefix = (strcmp(dirPath, "/") == 0) ? "/" : String(dirPath) + "/";
        photoPaths[numPhotos++] = prefix + String(name);
      }
    }
    entry.close();
  }
  dir.close();
}

void scanPhotos() {
  numPhotos = 0;
  scanFolder("/photos");
  if (numPhotos == 0) scanFolder("/Photos");
  if (numPhotos == 0) scanFolder("/");

  for (int i = 0; i < numPhotos - 1; i++) {
    for (int j = i + 1; j < numPhotos; j++) {
      if (photoPaths[j] < photoPaths[i]) {
        String tmp = photoPaths[i];
        photoPaths[i] = photoPaths[j];
        photoPaths[j] = tmp;
      }
    }
  }
}

// --- WAV ヘッダ解析＆リングバッファ制御 ---
bool parseWavHeader(FsFile& f, WavInfo& info) {
  uint8_t hdr[12];
  if (f.read(hdr, 12) != 12) return false;
  if (memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) return false;

  bool gotFmt = false, gotData = false;
  while (f.available() >= 8) {
    uint8_t ch[8];
    if (f.read(ch, 8) != 8) break;
    uint32_t sz = (uint32_t)ch[4] | ((uint32_t)ch[5] << 8) | ((uint32_t)ch[6] << 16) | ((uint32_t)ch[7] << 24);
    if (memcmp(ch, "fmt ", 4) == 0 && sz >= 16) {
      uint8_t fmt[16];
      if (f.read(fmt, 16) != 16) return false;
      info.channels      = fmt[2] | (fmt[3] << 8);
      info.sampleRate    = (uint32_t)fmt[4] | ((uint32_t)fmt[5] << 8) | ((uint32_t)fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
      info.bitsPerSample = fmt[14] | (fmt[15] << 8);
      if (sz > 16) f.seekCur(sz - 16);
      gotFmt = true;
    } else if (memcmp(ch, "data", 4) == 0) {
      info.dataOffset = f.position();
      info.dataSize   = sz;
      gotData = true;
      break;
    } else {
      f.seekCur(sz + (sz & 1));
    }
  }
  return gotFmt && gotData && (info.bitsPerSample == 8 || info.bitsPerSample == 16) && info.sampleRate >= 4000;
}

void stopAudio() {
  isPlaying = false;
  delay(8);
  if (wavFile) wavFile.close();
  ringHead = 0;
  ringTail = 0;
  fileEof = false;
  dataBytesRead = 0;
  curHasWav = false;
  audioEndedMs = 0;
}

void startSlideAudio(const String& jpgPath) {
  String wp = findMatchingWav(jpgPath);
  if (wp.length() == 0) return;

  wavFile = pb.sd.open(wp.c_str(), O_RDONLY);
  if (!wavFile || !parseWavHeader(wavFile, wavInfo)) {
    if (wavFile) wavFile.close();
    return;
  }

  ringHead = 0;
  ringTail = 0;
  fileEof = false;
  dataBytesRead = 0;
  wavBits = wavInfo.bitsPerSample;
  wavCh   = wavInfo.channels;
  uint64_t osRate = (uint64_t)wavInfo.sampleRate * 2ULL;
  halfPeriodQ16 = (uint32_t)((1000000ULL << 16) / osRate);

  for (int k = 0; k < 6 && !fileEof; k++) {
    uint32_t rem = (wavInfo.dataSize > dataBytesRead) ? (wavInfo.dataSize - dataBytesRead) : 0;
    if (rem == 0) { fileEof = true; break; }
    uint32_t headIdx = ringHead & RING_MASK;
    uint32_t want = min(min((uint32_t)4096, RING_SIZE - headIdx), rem);
    int n = wavFile.read(&ringBuf[headIdx], want);
    if (n > 0) { ringHead += (uint32_t)n; dataBytesRead += (uint32_t)n; }
    else { fileEof = true; break; }
  }
  curHasWav = true;
  isPlaying = true;
}

void refillRingBuffer() {
  if (!isPlaying || fileEof || !wavFile) return;
  if (dataBytesRead >= wavInfo.dataSize) { fileEof = true; return; }
  uint32_t used = (ringHead - ringTail) & RING_MASK;
  uint32_t freeSpace = (RING_SIZE - 1) - used;
  if (freeSpace < 2048) return;

  uint32_t rem = wavInfo.dataSize - dataBytesRead;
  uint32_t toRead = min(min(freeSpace, (uint32_t)4096), rem);
  uint32_t headIdx = ringHead & RING_MASK;
  uint32_t firstChunk = min(toRead, RING_SIZE - headIdx);
  int n = wavFile.read(&ringBuf[headIdx], firstChunk);
  if (n > 0) {
    ringHead += (uint32_t)n;
    dataBytesRead += (uint32_t)n;
    if (dataBytesRead >= wavInfo.dataSize) fileEof = true;
  } else {
    fileEof = true;
  }
}

// --- 上部 18px オーバーレイ（字幕等を隠さない）---
void restoreTopStrip() {
  tft.pushImage(0, 0, 240, TOP_BAR_H, reinterpret_cast<const lgfx::swap565_t*>(topStrip));
}

void drawTopOverlay() {
  bool showOsd = (osdUntilMs != 0 && (long)(osdUntilMs - millis()) > 0);
  if (!showHud && !showOsd && !isPaused) {
    restoreTopStrip();
    return;
  }

  if (showHud) {
    tft.fillRect(0, 0, 240, TOP_BAR_H, 0x0842);
    tft.setFont(&fonts::Font0);
    tft.setTextColor(TFT_WHITE, 0x0842);
    tft.setCursor(5, 5);
    String shortName = photoPaths[curIdx];
    int slash = shortName.lastIndexOf('/');
    if (slash >= 0) shortName = shortName.substring(slash + 1);
    if (shortName.length() > 11) shortName = shortName.substring(0, 10) + "~";
    tft.printf("%d/%d %s", curIdx + 1, numPhotos, shortName.c_str());

    if (curHasWav) {
      tft.setTextColor(0xFFE6, 0x0842);
      tft.setCursor(138, 5);
      tft.printf("V:%3d%%", VOL_PCT[volLevelIdx]);
    }
    tft.setTextColor((!isPaused && autoPlay) ? TFT_GREEN : TFT_YELLOW, 0x0842);
    tft.setCursor(196, 5);
    tft.print(isPaused ? "PAUSE" : (autoPlay ? (curHasWav ? "SYNC" : "LOOP") : "STOP"));
  } else {
    restoreTopStrip();
    tft.setFont(&fonts::Font0);
    if (isPaused) {
      tft.fillRect(190, 2, 46, 13, TFT_BLACK);
      tft.drawRect(190, 2, 46, 13, TFT_YELLOW);
      tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      tft.setCursor(198, 5);
      tft.print("PAUSE");
    }
    if (showOsd) {
      tft.fillRect(4, 2, 74, 13, TFT_BLACK);
      tft.drawRect(4, 2, 74, 13, 0xFFE6);
      tft.setTextColor(0xFFE6, TFT_BLACK);
      tft.setCursor(10, 5);
      tft.printf("VOL %3d%%", VOL_PCT[volLevelIdx]);
    }
  }
}

void showCurrentPhoto() {
  if (numPhotos <= 0) return;

  stopAudio();
  memset(topStrip, 0, sizeof(topStrip));

  const char* path = photoPaths[curIdx].c_str();
  tft.fillScreen(TFT_BLACK);
  if (jpeg.open(path, myOpen, myClose, myRead, mySeek, JPEGDraw)) {
    jpeg.setPixelType(RGB565_BIG_ENDIAN);
    jpeg.setMaxOutputSize(DMA_PIXELS / 64);

    int scaleOpt = 0;
    int imgW = jpeg.getWidth(), imgH = jpeg.getHeight();
    if (imgW > 480 || imgH > 480) { scaleOpt = JPEG_SCALE_QUARTER; imgW /= 4; imgH /= 4; }
    else if (imgW > 240 || imgH > 240) { scaleOpt = JPEG_SCALE_HALF; imgW /= 2; imgH /= 2; }
    int ox = max(0, (240 - imgW) / 2);
    int oy = max(0, (240 - imgH) / 2);

    tft.startWrite();
    jpeg.decode(ox, oy, scaleOpt);
    tft.waitDMA();
    tft.endWrite();
    jpeg.close();
  }

  startSlideAudio(photoPaths[curIdx]);
  drawTopOverlay();
  lastSlideMs = millis();
  audioEndedMs = 0;
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  volGainQ8 = VOL_STEPS_Q8[volLevelIdx];

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 12);
  tft.println("音声同期スライドショー");

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("\nSDカードが見つかりません");
    while (true) delay(100);
  }

  scanPhotos();
  if (numPhotos == 0) {
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.println("\n/photos/ に画像がありません");
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.println("\n01.jpg と同名の 01.wav 等を");
    tft.println("/photos/ に保存してください。");
    while (true) delay(100);
  }
  showCurrentPhoto();
}

void loop() {
  pb.update();
  refillRingBuffer();

  if (osdUntilMs != 0 && (long)(millis() - osdUntilMs) >= 0) {
    osdUntilMs = 0;
    drawTopOverlay();
  }

  if (pb.wasPressed(PB_BTN_RIGHT)) {
    isPaused = false;
    curIdx = (curIdx + 1) % numPhotos;
    showCurrentPhoto();
  } else if (pb.wasPressed(PB_BTN_LEFT)) {
    isPaused = false;
    curIdx = (curIdx + numPhotos - 1) % numPhotos;
    showCurrentPhoto();
  } else if (pb.wasPressed(PB_BTN_A)) {
    isPaused = !isPaused;
    drawTopOverlay();
  } else if (pb.wasPressed(PB_BTN_B)) {
    showHud = !showHud;
    drawTopOverlay();
  } else if (pb.wasPressed(PB_BTN_UP)) {
    if (volLevelIdx < 7) {
      volLevelIdx++;
      volGainQ8 = VOL_STEPS_Q8[volLevelIdx];
    }
    osdUntilMs = millis() + 1200;
    drawTopOverlay();
  } else if (pb.wasPressed(PB_BTN_DOWN)) {
    if (volLevelIdx > 0) {
      volLevelIdx--;
      volGainQ8 = VOL_STEPS_Q8[volLevelIdx];
    }
    osdUntilMs = millis() + 1200;
    drawTopOverlay();
  }

  // 自動ループ送り（WAV 同期 or 3.5 秒タイマー）
  if (autoPlay && !isPaused && numPhotos > 1) {
    if (curHasWav) {
      uint32_t frameBytes = (uint32_t)(wavBits / 8) * (uint32_t)wavCh;
      uint32_t avail = (ringHead - ringTail) & RING_MASK;
      if (isPlaying && fileEof && (avail < frameBytes)) {
        if (audioEndedMs == 0) {
          audioEndedMs = millis();
        } else if (millis() - audioEndedMs >= POST_AUDIO_GAP_MS) {
          curIdx = (curIdx + 1) % numPhotos; // 最終スライド後は 0 番へループ
          showCurrentPhoto();
        }
      }
    } else if (millis() - lastSlideMs >= SLIDE_INTERVAL_MS) {
      curIdx = (curIdx + 1) % numPhotos;
      showCurrentPhoto();
    }
  }
  delay(4);
}

// --- Core 1: 11-bit PWM ＋ 2x 補間オーバーサンプリング ＋ 1次ΔΣノイズシェーピング ---
void setup1() {
  gpio_set_function(PB_PIN_SPEAKER, GPIO_FUNC_PWM);
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  gpio_set_slew_rate(PB_PIN_SPEAKER, GPIO_SLEW_RATE_FAST);
  uint slice = pwm_gpio_to_slice_num(PB_PIN_SPEAKER);
  pwm_config cfg = pwm_get_default_config();
  pwm_config_set_clkdiv(&cfg, 1.0f);
  pwm_config_set_wrap(&cfg, PWM_WRAP);
  pwm_init(slice, &cfg, true);
  pwm_set_gpio_level(PB_PIN_SPEAKER, PWM_WRAP / 2);
}

static inline void outputShapedSample(int32_t sample16, int32_t& errAcc) {
  int32_t scaled = (sample16 * (int32_t)volGainQ8) >> 8;
  if (scaled > 32767) scaled = 32767;
  else if (scaled < -32768) scaled = -32768;

  int32_t u16 = scaled + 32768;
  int32_t shaped = u16 + errAcc;
  int32_t q = shaped >> 5;
  if (q < 0) q = 0;
  else if (q > PWM_WRAP) q = PWM_WRAP;
  errAcc = shaped - (q << 5);

  pwm_set_gpio_level(PB_PIN_SPEAKER, (uint16_t)q);
}

void loop1() {
  static uint64_t nextTimeQ16 = 0;
  static int32_t  prevSample  = 0;
  static int32_t  curSample   = 0;
  static int32_t  errAcc      = 0;
  static bool     oddPhase    = false;

  if (!isPlaying || isPaused) {
    pwm_set_gpio_level(PB_PIN_SPEAKER, PWM_WRAP / 2);
    nextTimeQ16 = time_us_64() << 16;
    prevSample = 0;
    curSample  = 0;
    errAcc     = 0;
    oddPhase   = false;
    delayMicroseconds(200);
    return;
  }

  uint64_t nowQ16 = time_us_64() << 16;
  if ((int64_t)(nowQ16 - nextTimeQ16) < 0) return;
  nextTimeQ16 += (uint64_t)halfPeriodQ16;
  if ((int64_t)(nowQ16 - nextTimeQ16) > (5000ULL << 16)) {
    nextTimeQ16 = nowQ16 + (uint64_t)halfPeriodQ16;
  }

  if (!oddPhase) {
    uint32_t frameBytes = (uint32_t)(wavBits / 8) * (uint32_t)wavCh;
    uint32_t avail = (ringHead - ringTail) & RING_MASK;
    if (avail < frameBytes) return;

    int32_t sample16 = 0;
    uint32_t t = ringTail;
    if (wavBits == 16) {
      int16_t l = (int16_t)((uint16_t)ringBuf[t & RING_MASK] | ((uint16_t)ringBuf[(t + 1) & RING_MASK] << 8));
      if (wavCh == 2) {
        int16_t r = (int16_t)((uint16_t)ringBuf[(t + 2) & RING_MASK] | ((uint16_t)ringBuf[(t + 3) & RING_MASK] << 8));
        sample16 = ((int32_t)l + (int32_t)r) >> 1;
      } else {
        sample16 = l;
      }
    } else {
      int32_t l = ((int32_t)ringBuf[t & RING_MASK] - 128) << 8;
      if (wavCh == 2) {
        int32_t r = ((int32_t)ringBuf[(t + 1) & RING_MASK] - 128) << 8;
        sample16 = (l + r) >> 1;
      } else {
        sample16 = l;
      }
    }
    ringTail = t + frameBytes;

    prevSample = curSample;
    curSample  = sample16;
    outputShapedSample((prevSample + curSample) >> 1, errAcc);
  } else {
    outputShapedSample(curSample, errAcc);
  }
  oddPhase = !oddPhase;
}
