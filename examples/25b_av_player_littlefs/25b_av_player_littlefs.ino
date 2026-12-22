/* 25b_av_player_littlefs (Pico Audio and Video Player using LittleFS)
 * by: Kei Komachiya (2024, revised 2026)
 *
 * SD カード内の WAV 音声ファイルを内蔵 Flash（LittleFS 領域）へコピーしてから
 * Core 0 で音声再生、Core 1 で MJPEG 映像再生を行う学習用サンプルです。
 * LittleFS による内蔵フラッシュファイルシステムの読み書きを学べます。
 *
 * 【Arduino IDE の設定】
 *   Tools > Flash Size : 2MB (Sketch: 1MB, FS: 1MB)
 *   Tools > CPU Speed  : 250 MHz (Overclock)
 *
 * ※長尺の音楽再生には 25a_wav_player、音ズレなし単一AVI動画再生には 26_avi_parser を推奨します。
 */
#if !defined(ARDUINO_ARCH_RP2040)
#error For RP2040 only
#endif

#include "AVPlayer.h"
static AVPlayer avPlayer;

#define SPEAKER_PIN 2
#define FPS 30
#define OFFSET 13
#define SPS 8000
#define MJPEG_BUFFER_SIZE (240 * 240 * 2 / 4)

#define VIDEOFILE "/demo_240_30f_8k16b.avi"
#define SOUNDFILE "/demo_8b8k.wav"

volatile bool ready = false;
volatile bool initFailed = false;

void showErrorScreen(const char* line1, const char* line2) {
  tft.fillScreen(TFT_BLACK);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setCursor(10, 40);
  tft.println("LittleFS AV Player");
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(10, 86);
  tft.println(line1);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 126);
  tft.println(line2);
  tft.setCursor(10, 166);
  tft.println("※Flash Size: 2MB(1M/1M)設定");
  tft.println("  とSD内ファイルを確認してください");
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  avPlayer.setTFT(0, 1);
  avPlayer.setPWM(SPS, SPEAKER_PIN, 39.0625f, 255);

  if (!avPlayer.setSD_FS()) {
    initFailed = true;
    showErrorScreen("SD / LittleFS 初期化失敗", "SDカードとFS設定を確認");
    return;
  }
  if (!avPlayer.copySD2FS(SOUNDFILE)) {
    initFailed = true;
    showErrorScreen("WAVが見つかりません", SOUNDFILE " をSDへ配置");
    return;
  }
  ready = true;
}

void loop() {
  if (initFailed || !ready) {
    delay(50); // エラー時に USB 自動リセットを妨げないよう安全待機
    return;
  }
  if (avPlayer.playWAV(SOUNDFILE, SPEAKER_PIN, SPS, OFFSET, FPS)) {
    avPlayer.closeWAV(SOUNDFILE);
  }
}

void setup1() {
  while (!ready && !initFailed) {
    delay(10);
  }
  if (initFailed) return;
  avPlayer.setVIDEO(VIDEOFILE, MJPEG_BUFFER_SIZE, 0, 0, 240, 240);
}

void loop1() {
  if (initFailed || !ready) {
    delay(50);
    return;
  }
  if (!avPlayer.playAVI()) {
    tft.setTextColor(TFT_DARKGREEN, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Fin", tft.width() / 2, tft.height() / 2);
    while (true) {
      delay(100);
    }
  }
}
