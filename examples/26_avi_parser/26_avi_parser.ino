/* 26_avi_parser for PicoBits (v2: LovyanGFX + SdFat SPI/SDIO + Pico/Pico 2 自動判別)
 *
 * SDカードに記録された AVI 形式の映像＋音声ファイルを自動スキャンして同期再生・FPS計測します。
 * 通常版Pico(SPI)・SDIO版Pico・SDIO版Pico 2 のいずれでもコード変更なしで動作します。
 *
 * 操作:
 *   ・A ボタン / シリアル 'm' ：通常再生（30fps同期＋音声）⇄ 最大FPSベンチマーク切替
 *   ・B ボタン / シリアル 's' ：SDカード内の次の .avi ファイルへ切替
 *   ・十字キー 上 / 下 / '+' '-'：音量調整（0.0x MUTE 〜 9.0x、画面に音量バーOSD表示）
 *   ・シリアル 'r'            ：頭出し（最初から再生）
 *
 * ffmpeg変換例（30 fps・音声付き）:
 *   ffmpeg -i input.mp4 -vcodec mjpeg -pix_fmt yuvj420p -q:v 8 -r 30 \
 *          -vf "scale=240:240:force_original_aspect_ratio=increase,crop=240:240" \
 *          -acodec pcm_s16le -ar 8000 -ac 1 demo_240_30f_8k16b.avi
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 */
#include <PicoBits.h>
#include <PicoBitsAVI.h>

static constexpr int MAX_AVI_FILES = 32;
String aviFiles[MAX_AVI_FILES];
int numAviFiles = 0;

// 体感しやすい対数ステップの音量テーブル（0=MUTE 〜 7=MAX 9.0x）
static constexpr int NUM_VOL_STEPS = 8;
const float VOL_STEPS[NUM_VOL_STEPS] = { 0.0f, 0.3f, 0.7f, 1.4f, 2.5f, 4.0f, 6.0f, 9.0f };
int volStepIdx = 5; // 初期 4.0x (+12 dB)

PicoBitsAVI player;
int currentFileIdx = 0;
bool benchmarkMode = false;
unsigned long lastLogMs = 0;
unsigned long volOsdUntilMs = 0;

bool hasAviExtension(const char* name) {
  size_t len = strlen(name);
  if (len < 4) return false;
  const char* ext = name + len - 4;
  return (ext[0] == '.' &&
          (ext[1] == 'a' || ext[1] == 'A') &&
          (ext[2] == 'v' || ext[2] == 'V') &&
          (ext[3] == 'i' || ext[3] == 'I'));
}

void scanAviFiles() {
  numAviFiles = 0;
  FsFile root = pb.sd.open("/");
  if (!root) return;
  FsFile entry;
  char name[96];
  while (entry.openNext(&root, O_RDONLY) && numAviFiles < MAX_AVI_FILES) {
    if (!entry.isDir()) {
      entry.getName(name, sizeof(name));
      if (name[0] != '.' && hasAviExtension(name)) {
        aviFiles[numAviFiles++] = String("/") + String(name);
      }
    }
    entry.close();
  }
  root.close();

  for (int i = 0; i < numAviFiles - 1; i++) {
    for (int j = i + 1; j < numAviFiles; j++) {
      if (aviFiles[j] < aviFiles[i]) {
        String tmp = aviFiles[i]; aviFiles[i] = aviFiles[j]; aviFiles[j] = tmp;
      }
    }
  }
  Serial.printf("Found %d AVI file(s):\n", numAviFiles);
  for (int i = 0; i < numAviFiles; i++) {
    Serial.printf("  [%d] %s\n", i, aviFiles[i].c_str());
  }
}

void runQuickSDBenchmark() {
  static uint8_t buf[512 * 16];
  const uint32_t totalSectors = 2048;
  uint32_t t0 = micros();
  bool ok = true;
  for (uint32_t s = 0; s < totalSectors; s += 16) {
    if (!pb.sd.card()->readSectors(s, buf, 16)) { ok = false; break; }
  }
  uint32_t dt = micros() - t0;
  cid_t cid;
  char pnm[6] = {0};
  uint8_t mid = 0;
  if (pb.sd.card()->readCID(&cid)) {
    mid = cid.mid;
    memcpy(pnm, cid.pnm, 5);
  }
  double gb = (double)pb.sd.card()->sectorCount() * 512.0 / (1024.0 * 1024.0 * 1024.0);
  float mbs = (ok && dt > 0) ? ((totalSectors * 512.0f / (1024.0f * 1024.0f)) / (dt / 1000000.0f)) : 0.0f;

  Serial.printf("Board : %s @ %lu MHz\n", pb.boardName(), (unsigned long)(F_CPU / 1000000UL));
  Serial.printf("SD    : %s (%.1f MHz) | MID=0x%02X PNM='%s' (%.2f GB)\n",
                pb.sdModeName(), pb.storage.clockMHz(), mid, pnm, gb);
  Serial.printf("SD Raw Read (1MB): %.2f MB/s\n", mbs);
  tft.printf("Card: %s (%.1fGB)\n", pnm, gb);
  tft.printf("Read: %.2f MB/s\n", mbs);
}

void drawVolumeOSD() {
  float g = VOL_STEPS[volStepIdx];
  tft.fillRoundRect(16, 200, 208, 32, 6, 0x0842);
  tft.drawRoundRect(16, 200, 208, 32, 6, TFT_YELLOW);

  tft.setFont(&fonts::Font2);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor((volStepIdx == 0) ? TFT_RED : TFT_YELLOW, 0x0842);
  tft.setCursor(24, 208);
  if (volStepIdx == 0) tft.print("MUTE   ");
  else                 tft.printf("VOL %.1fx", g);

  // 7 セグメント音量バー
  for (int i = 1; i < NUM_VOL_STEPS; i++) {
    uint16_t col = (i <= volStepIdx) ? ((i >= 6) ? TFT_ORANGE : TFT_GREEN) : 0x2945;
    tft.fillRect(102 + (i - 1) * 16, 207, 12, 18, col);
  }
}

void adjustVolume(int delta) {
  int next = volStepIdx + delta;
  if (next < 0) next = 0;
  if (next >= NUM_VOL_STEPS) next = NUM_VOL_STEPS - 1;
  volStepIdx = next;
  player.setAudioGain(VOL_STEPS[volStepIdx]);
  volOsdUntilMs = millis() + 1800; // 1.8秒間 画面下部に音量バーを表示！
  drawVolumeOSD();
  Serial.printf("[Audio] Step %d/%d -> Gain = %.1fx\n", volStepIdx, NUM_VOL_STEPS - 1, VOL_STEPS[volStepIdx]);
}

void startPlayback() {
  tft.fillScreen(TFT_BLACK);
  if (numAviFiles <= 0) {
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(0, 20);
    tft.println("SDカードに .avi ファイルが");
    tft.println("見つかりません");
    return;
  }
  player.setAudioGain(VOL_STEPS[volStepIdx]);
  bool opened = false;
  for (int attempt = 0; attempt < numAviFiles; attempt++) {
    const char* path = aviFiles[currentFileIdx].c_str();
    if (player.open(tft, pb.storage, path, PB_PIN_SPEAKER, !benchmarkMode, true)) {
      opened = true;
      break;
    }
    currentFileIdx = (currentFileIdx + 1) % numAviFiles;
  }
  if (!opened) {
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(0, 20);
    tft.println("再生できるAVIが見つかりません");
    return;
  }
  volOsdUntilMs = millis() + 1400; // 再生開始時にも現在の音量を軽く表示
}

void setup() {
  Serial.begin(115200);
  pb.begin();

  unsigned long t0 = millis();
  while (!Serial && (millis() - t0 < 1500)) delay(10);

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(0, 0);
  tft.printf("%s\n", pb.boardName());

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("SDカードの初期化に失敗しました");
    while (true) delay(100);
  }

  tft.printf("SD: %s (%.1fMHz)\n", pb.sdModeName(), pb.storage.clockMHz());
  runQuickSDBenchmark();
  scanAviFiles();
  tft.printf("AVI files: %d\n", numAviFiles);
  delay(800);
  startPlayback();
}

void loop() {
  pb.update();

  if (Serial.available()) {
    int c = Serial.read();
    if (c == 'm' || c == 'M')      { benchmarkMode = !benchmarkMode; startPlayback(); return; }
    else if (c == 's' || c == 'S') { if (numAviFiles > 0) currentFileIdx = (currentFileIdx + 1) % numAviFiles; startPlayback(); return; }
    else if (c == 'r' || c == 'R') { startPlayback(); return; }
    else if (c == '+' || c == '=') { adjustVolume(+1); }
    else if (c == '-')             { adjustVolume(-1); }
  }

  if (pb.wasPressed(PB_BTN_A))    { benchmarkMode = !benchmarkMode; startPlayback(); return; }
  if (pb.wasPressed(PB_BTN_B))    { if (numAviFiles > 0) currentFileIdx = (currentFileIdx + 1) % numAviFiles; startPlayback(); return; }
  if (pb.wasPressed(PB_BTN_UP))   { adjustVolume(+1); }
  if (pb.wasPressed(PB_BTN_DOWN)) { adjustVolume(-1); }

  if (player.isPlaying()) {
    if (!player.update()) {
      startPlayback();
    } else {
      // 音量変更直後はフレーム描画の直後に音量 OSD を重ねて見やすく表示！
      if (millis() < volOsdUntilMs) {
        drawVolumeOSD();
      }
      if (millis() - lastLogMs >= 1000) {
        lastLogMs = millis();
        const auto& st = player.stats();
        Serial.printf("[%s | %s | %s | %s | Vol:%.1fx] FPS: %5.2f | SD: %5.2f ms | Dec+DMA: %5.2f ms\n",
                      pb.boardName(), pb.sdModeName(),
                      benchmarkMode ? "BENCH" : "SYNC",
                      aviFiles[currentFileIdx].c_str(), VOL_STEPS[volStepIdx],
                      st.fps, st.avgSdReadMs, st.avgDecodeDmaMs);
      }
    }
  }
}

void setup1() {}
void loop1() {
  player.updateAudio();
}
