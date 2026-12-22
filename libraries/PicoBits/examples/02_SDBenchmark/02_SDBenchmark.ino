#include <PicoBits.h>

void setup() {
  Serial.begin(115200);
  pb.begin();

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(0, 0);
  tft.printf("Board: %s\n", pb.boardName());
  tft.printf("CPU  : %lu MHz\n", (unsigned long)(F_CPU / 1000000UL));
  tft.println("SDカード初期化中...");

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("SD初期化に失敗しました");
    Serial.println("SD init failed!");
    return;
  }

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.printf("Mode : %s\n", pb.sdModeName());
  tft.printf("Clock: %.1f MHz\n", pb.storage.clockMHz());

  Serial.printf("Board: %s (%lu MHz)\n", pb.boardName(), (unsigned long)(F_CPU / 1000000UL));
  Serial.printf("SD   : %s (%.2f MHz)\n", pb.sdModeName(), pb.storage.clockMHz());

  // 2 MB sequential raw read benchmark
  static uint8_t buf[512 * 32]; // 16 KB
  const uint32_t totalSectors = 4096;
  uint32_t t0 = micros();
  bool ok = true;
  for (uint32_t s = 0; s < totalSectors; s += 32) {
    if (!pb.sd.card()->readSectors(s, buf, 32)) {
      ok = false;
      break;
    }
  }
  uint32_t dt = micros() - t0;

  if (ok && dt > 0) {
    float mbs = (totalSectors * 512.0f / (1024.0f * 1024.0f)) / (dt / 1000000.0f);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.printf("\nRead : %.2f MB/s\n", mbs);
    Serial.printf("Raw Read (2MB, 16KB chunks): %.2f MB/s\n", mbs);
  }
}

void loop() {
}
