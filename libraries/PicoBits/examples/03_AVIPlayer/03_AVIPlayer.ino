/* AVIParser for PicoBits (v2: LovyanGFX + SdFat SPI/SDIO + Pico/Pico 2 自動判別)
 *
 * SDカードに記録されたAVI形式の映像＋音声ファイルを再生・FPS計測するサンプルコード。
 * 通常版Pico(SPI)・SDIO版Pico・SDIO版Pico 2 のいずれでもコード変更なしで動作します。
 *
 * 操作:
 *   Aボタン / シリアル 'm': 通常再生（24fps＋音声） <-> 最大FPSベンチマーク切替
 *   Bボタン / シリアル 's': 動画ファイル切替 (SDカード内のAVI切替)
 *   シリアル 'r': 頭出し（最初から再生）
 *
 * ffmpeg変換例:
 *   ffmpeg -i input.mp4 -vf scale=240:240 -vcodec mjpeg -q:v 8 -r 24 \
 *          -acodec pcm_s16le -ar 8000 -ac 1 demo_240_30f_8k16b.avi
 */
#include <PicoBits.h>
#include <PicoBitsAVI.h>

static const char* AVI_FILES[] = {
  "/demo_240_30f_8k16b.avi",
  "/demo_intro.avi",
};
static constexpr int NUM_AVI_FILES = sizeof(AVI_FILES) / sizeof(AVI_FILES[0]);

PicoBitsAVI player;
int currentFileIdx = 0;
bool benchmarkMode = false;
unsigned long lastLogMs = 0;

void runQuickSDBenchmark() {
  static uint8_t buf[512 * 16]; // 8 KB
  const uint32_t totalSectors = 2048; // 1 MB
  uint32_t t0 = micros();
  bool ok = true;
  for (uint32_t s = 0; s < totalSectors; s += 16) {
    if (!pb.sd.card()->readSectors(s, buf, 16)) {
      ok = false;
      break;
    }
  }
  uint32_t dt = micros() - t0;
  cid_t cid;
  char pnm[6] = {0};
  uint8_t mid = 0;
  if (pb.sd.card()->readCID(&cid)) {
    mid = cid.mid;
    memcpy(pnm, cid.pnm, 5);
  }
  double gb = static_cast<double>(pb.sd.card()->sectorCount()) * 512.0 / (1024.0 * 1024.0 * 1024.0);
  float mbs = (ok && dt > 0) ? ((totalSectors * 512.0f / (1024.0f * 1024.0f)) / (dt / 1000000.0f)) : 0.0f;

  Serial.printf("Board : %s @ %lu MHz\n", pb.boardName(), (unsigned long)(F_CPU / 1000000UL));
  Serial.printf("SD    : %s (%.1f MHz) | MID=0x%02X PNM='%s' (%.2f GB)\n",
                pb.sdModeName(), pb.storage.clockMHz(), mid, pnm, gb);
  Serial.printf("SD Raw Read (1MB, 8KB chunks): %.2f MB/s (%.0f KB/s)\n", mbs, mbs * 1024.0f);

  tft.printf("Card: %s (%.1fGB)\n", pnm, gb);
  tft.printf("Read: %.2f MB/s\n", mbs);
}

void startPlayback() {
  tft.fillScreen(TFT_BLACK);
  // 見つからないファイルは自動で次の候補へスキップ
  bool opened = false;
  for (int attempt = 0; attempt < NUM_AVI_FILES; attempt++) {
    const char* path = AVI_FILES[currentFileIdx];
    if (player.open(tft, pb.storage, path, PB_PIN_SPEAKER, !benchmarkMode, true)) {
      opened = true;
      break;
    }
    currentFileIdx = (currentFileIdx + 1) % NUM_AVI_FILES;
  }
  if (!opened) {
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(0, 20);
    tft.println("再生できるAVIが見つかりません");
    return;
  }

  const char* path = AVI_FILES[currentFileIdx];

  const auto& st = player.stats();
  Serial.printf("\n=== Playing %s (%s) ===\n", path, benchmarkMode ? "MAX FPS BENCHMARK" : "NORMAL + AUDIO");
  Serial.printf("Video: %lux%lu @ %.2f fps | Audio: %lu Hz %u-bit %u ch\n",
                (unsigned long)st.videoWidth, (unsigned long)st.videoHeight, st.targetFps,
                (unsigned long)st.audioRate, st.audioBits, st.audioChannels);
}

void setup() {
  Serial.begin(115200);
  pb.begin();

  // Wait briefly for USB Serial so startup diagnostics are visible
  unsigned long t0 = millis();
  while (!Serial && (millis() - t0 < 2000)) delay(10);

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(0, 0);
  tft.printf("%s\n", pb.boardName());

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("SDカードの初期化に失敗しました");
    Serial.println("SD initialization failed!");
    while (true) delay(100);
  }

  tft.printf("SD: %s (%.1fMHz)\n", pb.sdModeName(), pb.storage.clockMHz());
  runQuickSDBenchmark();
  delay(800);
  startPlayback();
}

void loop() {
  pb.update();

  if (Serial.available()) {
    int c = Serial.read();
    if (c == 'm' || c == 'M') {
      benchmarkMode = !benchmarkMode;
      startPlayback();
      return;
    } else if (c == 's' || c == 'S') {
      currentFileIdx = (currentFileIdx + 1) % NUM_AVI_FILES;
      startPlayback();
      return;
    } else if (c == 'r' || c == 'R') {
      startPlayback();
      return;
    }
  }

  if (pb.wasPressed(PB_BTN_A)) {
    benchmarkMode = !benchmarkMode;
    startPlayback();
    return;
  }
  if (pb.wasPressed(PB_BTN_B)) {
    currentFileIdx = (currentFileIdx + 1) % NUM_AVI_FILES;
    startPlayback();
    return;
  }

  if (player.isPlaying()) {
    if (!player.update()) {
      const auto& st = player.stats();
      Serial.printf("Finished %lu frames. Final FPS=%.2f (SD=%.2fms, Dec+DMA=%.2fms)\n",
                    (unsigned long)st.totalFrames, st.fps, st.avgSdReadMs, st.avgDecodeDmaMs);
      startPlayback();
    } else if (millis() - lastLogMs >= 1000) {
      lastLogMs = millis();
      const auto& st = player.stats();
      Serial.printf("[%s | %s | %s] FPS: %5.2f | SD: %5.2f ms | Dec+DMA: %5.2f ms | f=%lu\n",
                    pb.boardName(), pb.sdModeName(),
                    benchmarkMode ? "MAX" : "SYNC",
                    st.fps, st.avgSdReadMs, st.avgDecodeDmaMs, (unsigned long)st.totalFrames);
    }
  }
}

void setup1() {
}

void loop1() {
  player.updateAudio();
}
