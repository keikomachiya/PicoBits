/**************************************************************************
 * 25a_wav_player for PicoBits（SDカード直接ストリーミング WAV 音楽プレイヤー）
 *
 * SD カード内の WAV ファイル（*.wav）を自動スキャンし、Flash 容量上限なしで
 * フル尺の楽曲を直接ストリーミング再生します（8/16-bit、モノラル/ステレオ、8k〜44.1kHz対応）。
 * Core 0 が SD 読み込みとリアルタイム波形ビジュアライザー描画を行い、
 * Core 1 が専用タイマーで 10-bit 高速 PWM（GP2）へ安定出力します。
 *
 * ffmpeg 変換例（FLAC/MP3 → 高音質 22.05kHz 16-bit モノラル WAV）:
 *   ffmpeg -i input.flac -ac 1 -ar 22050 -acodec pcm_s16le -map_metadata -1 output.wav
 *
 * 操作:
 *   ・十字キー 右 / 左 ：次の曲 / 前の曲
 *   ・A ボタン         ：再生 / 一時停止
 *   ・十字キー 上 / 下 ：音量調整（0%〜200%）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include "hardware/pwm.h"

static constexpr int MAX_TRACKS = 32;
static constexpr uint32_t RING_SIZE = 32768; // 32 KB リングバッファ（44.1kHz 16-bit でも余裕）
static constexpr uint32_t RING_MASK = RING_SIZE - 1;
static constexpr uint16_t PWM_WRAP  = 2047;  // 11-bit PWM (~122.1 kHz キャリア @ 250MHz)

String tracks[MAX_TRACKS];
int numTracks = 0;
int trackIdx = 0;

// WAV フォーマット情報
struct WavInfo {
  uint32_t sampleRate;
  uint16_t channels;
  uint16_t bitsPerSample;
  uint32_t dataOffset;
  uint32_t dataSize;
};
WavInfo wavInfo = { 22050, 1, 16, 44, 0 };

FsFile wavFile;
uint8_t ringBuf[RING_SIZE];
volatile uint32_t ringHead = 0; // Core 0 が書く
volatile uint32_t ringTail = 0; // Core 1 が読む

volatile bool isPlaying = false;
volatile bool isPaused  = false;
volatile bool fileEof   = false;
volatile uint32_t bytesPlayed = 0;
volatile uint16_t volGainQ8   = 256; // 256 = 1.0x (100%), max 512 = 2.0x
volatile uint32_t halfPeriodQ16 = (22UL << 16) + 44286UL; // 2x オーバーサンプリング周期 (Q16 us)
volatile uint16_t wavBits = 16;
volatile uint16_t wavCh   = 1;

// リアルタイム波形ビジュアライザー用スナップショット（Core 1 -> Core 0）
static constexpr int VIS_SAMPLES = 60;
volatile int8_t visWave[VIS_SAMPLES];
volatile uint8_t visPos = 0;

LGFX_Sprite canvas(&tft);
bool motionEnabled = true; // Bボタンでキネティック黒線モーション ON/OFF
int volLevelIdx = 4; // 0..7
const uint16_t VOL_STEPS_Q8[8] = { 0, 64, 128, 192, 256, 336, 420, 512 };
const int      VOL_PCT[8]      = { 0, 25, 50, 75, 100, 130, 165, 200 };

bool isWavName(const char* name) {
  if (name[0] == '.') return false;
  size_t len = strlen(name);
  if (len < 4) return false;
  const char* e = name + len - 4;
  return e[0] == '.' && (e[1] == 'w' || e[1] == 'W') &&
         (e[2] == 'a' || e[2] == 'A') && (e[3] == 'v' || e[3] == 'V');
}

void scanWavFolder(const char* dirPath) {
  FsFile dir = pb.sd.open(dirPath);
  if (!dir || !dir.isDir()) return;
  FsFile entry;
  char name[96];
  while (entry.openNext(&dir, O_RDONLY) && numTracks < MAX_TRACKS) {
    if (!entry.isDir()) {
      entry.getName(name, sizeof(name));
      if (isWavName(name)) {
        String p = (strcmp(dirPath, "/") == 0) ? "/" : String(dirPath) + "/";
        tracks[numTracks++] = p + String(name);
      }
    }
    entry.close();
  }
  dir.close();
}

void scanTracks() {
  numTracks = 0;
  scanWavFolder("/");
  scanWavFolder("/music");
  for (int i = 0; i < numTracks - 1; i++) {
    for (int j = i + 1; j < numTracks; j++) {
      if (tracks[j] < tracks[i]) {
        String tmp = tracks[i]; tracks[i] = tracks[j]; tracks[j] = tmp;
      }
    }
  }
}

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

void refillRingBuffer() {
  if (!isPlaying || fileEof || !wavFile) return;
  uint32_t used = (ringHead - ringTail) & RING_MASK;
  uint32_t freeSpace = (RING_SIZE - 1) - used;
  if (freeSpace < 2048) return;

  uint32_t toRead = min(freeSpace, (uint32_t)4096);
  uint32_t headIdx = ringHead & RING_MASK;
  uint32_t firstChunk = min(toRead, RING_SIZE - headIdx);
  int n = wavFile.read(&ringBuf[headIdx], firstChunk);
  if (n > 0) {
    ringHead += (uint32_t)n;
  } else {
    fileEof = true;
  }
}

void openTrack(int idx) {
  isPlaying = false;
  delay(10); // Core 1 が確実にアイドルに入るのを待つ
  if (wavFile) wavFile.close();

  trackIdx = (idx + numTracks) % numTracks;
  wavFile = pb.sd.open(tracks[trackIdx].c_str(), O_RDONLY);
  if (!wavFile || !parseWavHeader(wavFile, wavInfo)) {
    if (wavFile) wavFile.close();
    return;
  }
  ringHead = 0;
  ringTail = 0;
  bytesPlayed = 0;
  fileEof = false;
  isPaused = false;
  wavBits = wavInfo.bitsPerSample;
  wavCh   = wavInfo.channels;
  // 2倍オーバーサンプリング時の正確な周期を Q16 固定小数点マイクロ秒で算出（端数ドリフトゼロ！）
  uint64_t osRate = (uint64_t)wavInfo.sampleRate * 2ULL;
  halfPeriodQ16 = (uint32_t)((1000000ULL << 16) / osRate);

  // 再生開始前にリングバッファをたっぷり先読み
  for (int k = 0; k < 6; k++) {
    uint32_t headIdx = ringHead & RING_MASK;
    int n = wavFile.read(&ringBuf[headIdx], min((uint32_t)4096, RING_SIZE - headIdx));
    if (n > 0) ringHead += n;
    else { fileEof = true; break; }
  }
  isPlaying = true;
}

void drawPlayerUI() {
  static constexpr uint16_t COL_BG      = 0x18E3; // 地のダークグレー
  static constexpr uint16_t COL_HEADER  = 0xCE59; // ヘッダ用ライトグレー（黒文字が映える）
  static constexpr uint16_t COL_PANEL   = 0x1082; // 波形パネル背景
  static constexpr uint16_t COL_BORDER  = 0x4A49; // モノクロ枠線
  static constexpr uint16_t COL_LEMON   = 0xFFE6; // レモンイエロー

  canvas.fillSprite(COL_BG);

  // ヘッダ（28px帯：文字を描画し、その上に加速しながら広がる黒線モーションを重ねる）
  canvas.fillRect(0, 0, 240, 28, COL_HEADER);
  canvas.drawFastHLine(0, 28, 240, COL_BORDER);

  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_BLACK, COL_HEADER);
  canvas.setCursor(10, 6);
  canvas.printf("WAV PLAYER[%d/%d]", trackIdx + 1, numTracks);

  if (isPaused) {
    canvas.setTextColor(0x4208, COL_HEADER);
    canvas.setCursor(188, 6);
    canvas.print("PAUSE");
  } else {
    canvas.setTextColor(TFT_RED, COL_HEADER);
    canvas.setCursor(194, 6);
    canvas.print("PLAY");
  }

  // キネティック黒線モーション（音のピークが大きい時のみ生成）:
  // 静かな場面は純白帯のまま静寂を保ち、音が大きく鳴った瞬間に発生源から
  // 左右外側へ加速しながら太くなって「WAV PLAYER」「PLAY」を横断します。
  struct KineticPair {
    float p;        // 進行度 0.0 -> 1.0
    float originX;  // 発生位置
    float strength; // 音の強さ 0.0 .. 1.0
    bool  active;
  };
  static constexpr int MAX_KINETIC = 8;
  static KineticPair kPairs[MAX_KINETIC] = {};
  static float swayT = 0.0f;
  static unsigned long lastSpawnMs = 0;

  int peakAmp = 0;
  for (int i = 0; i < VIS_SAMPLES; i++) {
    int a = abs((int)visWave[i]);
    if (a > peakAmp) peakAmp = a;
  }

  if (!isPaused && motionEnabled) {
    swayT += 0.07f;
    // ピーク振幅がしきい値（48）以上のとき黒線ペアを生成
    unsigned long nowMs = millis();
    if (peakAmp >= 48 && (nowMs - lastSpawnMs >= 160)) {
      for (int k = 0; k < MAX_KINETIC; k++) {
        if (!kPairs[k].active) {
          kPairs[k].active   = true;
          kPairs[k].p        = 0.0f;
          kPairs[k].originX  = 160.0f + sinf(swayT) * 26.0f;
          kPairs[k].strength = min(1.0f, (peakAmp - 40) / 87.0f);
          lastSpawnMs = nowMs;
          break;
        }
      }
    }

    // 発生済みの黒線ペアを加速しながら外側へ進める
    for (int k = 0; k < MAX_KINETIC; k++) {
      if (!kPairs[k].active) continue;
      kPairs[k].p += 0.048f + kPairs[k].strength * 0.025f;
      if (kPairs[k].p >= 1.0f) kPairs[k].active = false;
    }
  } else if (!motionEnabled) {
    for (int k = 0; k < MAX_KINETIC; k++) kPairs[k].active = false;
  }

  for (int k = 0; k < MAX_KINETIC; k++) {
    if (!kPairs[k].active) continue;
    float p = kPairs[k].p;
    float accel = p * p * (0.35f + 0.65f * p); // 中心でゆっくり→外へ向かって急加速
    int bw = 1 + (int)(accel * (8.0f + kPairs[k].strength * 9.0f));
    float ox = kPairs[k].originX;

    // 左方向へ加速しながら広がり「WAV PLAYER」を横断
    int lx = (int)(ox - accel * (ox + 20.0f)) - bw / 2;
    if (lx + bw > 0 && lx < 240) {
      int x0 = max(0, lx);
      int x1 = min(240, lx + bw);
      canvas.fillRect(x0, 0, x1 - x0, 28, TFT_BLACK);
    }

    // 右方向へ加速しながら広がり「PLAY」を横断
    int rx = (int)(ox + accel * (260.0f - ox)) - bw / 2;
    if (rx + bw > 0 && rx < 240) {
      int x0 = max(0, rx);
      int x1 = min(240, rx + bw);
      canvas.fillRect(x0, 0, x1 - x0, 28, TFT_BLACK);
    }
  }

  // 曲名（左寄せ x=14 で下の情報と美しく揃える）
  String name = tracks[trackIdx];
  int sl = name.lastIndexOf('/');
  if (sl >= 0) name = name.substring(sl + 1);
  if (name.endsWith(".wav") || name.endsWith(".WAV")) name = name.substring(0, name.length() - 4);
  if (name.length() > 21) name = name.substring(0, 20) + "~";

  canvas.setFont(&fonts::lgfxJapanGothic_16);
  canvas.setTextDatum(TL_DATUM);
  canvas.setTextColor(TFT_WHITE, COL_BG);
  canvas.setCursor(14, 40);
  canvas.print(name);

  // フォーマット情報（左寄せ x=14）
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(0xAD55, COL_BG);
  canvas.setCursor(14, 64);
  canvas.printf("%.1fkHz %ub 11b-DS | %s",
                wavInfo.sampleRate / 1000.0f, wavInfo.bitsPerSample, pb.sdModeName());

  // リアルタイム波形ビジュアライザー（モノクロ：白〜銀グラデ）
  canvas.fillRoundRect(14, 82, 212, 76, 6, COL_PANEL);
  canvas.drawRoundRect(14, 82, 212, 76, 6, COL_BORDER);
  canvas.drawFastHLine(16, 120, 208, 0x3186);
  int prevX = 18, prevY = 120;
  for (int i = 0; i < VIS_SAMPLES; i++) {
    int8_t s = visWave[(visPos + i) % VIS_SAMPLES];
    int x = 18 + (i * 204) / (VIS_SAMPLES - 1);
    int y = 120 - (s * 32) / 127;
    uint16_t col = (abs(s) > 75) ? TFT_WHITE : (abs(s) > 35) ? 0xCE59 : 0x8410;
    canvas.drawLine(prevX, prevY, x, y, col);
    prevX = x; prevY = y;
  }

  // 再生時間・プログレスバー（モノクロ白）
  uint32_t bytesPerSec = wavInfo.sampleRate * wavInfo.channels * (wavInfo.bitsPerSample / 8);
  uint32_t curSec = bytesPerSec ? (bytesPlayed / bytesPerSec) : 0;
  uint32_t totSec = bytesPerSec ? (wavInfo.dataSize / bytesPerSec) : 0;
  float prog = wavInfo.dataSize ? min(1.0f, (float)bytesPlayed / (float)wavInfo.dataSize) : 0.0f;

  canvas.drawRect(14, 168, 212, 10, COL_BORDER);
  canvas.fillRect(15, 169, (int)(210 * prog), 8, TFT_WHITE);

  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(0xDEFB, COL_BG);
  canvas.setCursor(14, 182);
  canvas.printf("%02lu:%02lu / %02lu:%02lu", curSec / 60, curSec % 60, totSec / 60, totSec % 60);

  // 音量バー（レモンイエロー！）
  canvas.setTextColor(COL_LEMON, COL_BG);
  canvas.setCursor(136, 182);
  canvas.printf("VOL:%3d%%", VOL_PCT[volLevelIdx]);
  canvas.drawRect(14, 202, 212, 8, COL_BORDER);
  canvas.fillRect(15, 203, (int)(210 * volLevelIdx / 7.0f), 6, COL_LEMON);

  // 操作ガイド（文字化けしない日本語表記）
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(0xAD55, COL_BG);
  canvas.setCursor(10, 218);
  canvas.print("左右:曲 A:停止 B:演出 上下:音量");

  canvas.pushSprite(0, 0);
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 12);
  tft.println("SD WAV プレイヤー");

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("\nSDカードが見つかりません");
    while (true) delay(100);
  }
  scanTracks();
  if (numTracks == 0) {
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.println("\n.wav ファイルが見つかりません");
    while (true) delay(100);
  }
  volGainQ8 = VOL_STEPS_Q8[volLevelIdx];
  openTrack(0);
}

void loop() {
  pb.update();
  refillRingBuffer();

  if (pb.wasPressed(PB_BTN_RIGHT)) openTrack(trackIdx + 1);
  if (pb.wasPressed(PB_BTN_LEFT))  openTrack(trackIdx - 1);
  if (pb.wasPressed(PB_BTN_A))     isPaused = !isPaused;
  if (pb.wasPressed(PB_BTN_B))     motionEnabled = !motionEnabled;
  if (pb.wasPressed(PB_BTN_UP) && volLevelIdx < 7) {
    volLevelIdx++;
    volGainQ8 = VOL_STEPS_Q8[volLevelIdx];
  }
  if (pb.wasPressed(PB_BTN_DOWN) && volLevelIdx > 0) {
    volLevelIdx--;
    volGainQ8 = VOL_STEPS_Q8[volLevelIdx];
  }

  // 曲終了したら自動で次の曲へ
  if (isPlaying && fileEof && (ringHead == ringTail)) {
    openTrack(trackIdx + 1);
  }

  static unsigned long lastUiMs = 0;
  if (millis() - lastUiMs >= 45) {
    lastUiMs = millis();
    drawPlayerUI();
  }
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
  // 音量ゲイン適用（飽和クランプ付き）
  int32_t scaled = (sample16 * (int32_t)volGainQ8) >> 8;
  if (scaled > 32767) scaled = 32767;
  else if (scaled < -32768) scaled = -32768;

  // 1次ΔΣノイズシェーピング：16-bit (0..65535) -> 11-bit PWM (0..2047)
  // 下位 5 bit の丸め誤差を次サンプルへ繰り越し、可聴域の量子化ノイズを劇的に低減！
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
  static uint16_t visDiv      = 0;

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
    // 偶数フェーズ：リングバッファから新サンプルを読み出し、前サンプルとの中点を補間出力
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
    bytesPlayed += frameBytes;

    prevSample = curSample;
    curSample  = sample16;
    outputShapedSample((prevSample + curSample) >> 1, errAcc);

    if (++visDiv >= 18) {
      visDiv = 0;
      int32_t vis = (curSample * (int32_t)volGainQ8) >> 16;
      if (vis > 127) vis = 127;
      else if (vis < -128) vis = -128;
      uint8_t vp = visPos;
      visWave[vp] = (int8_t)vis;
      visPos = (vp + 1) % VIS_SAMPLES;
    }
  } else {
    // 奇数フェーズ：現在サンプルをそのまま出力（2x オーバーサンプリング完了！）
    outputShapedSample(curSample, errAcc);
  }
  oddPhase = !oddPhase;
}
