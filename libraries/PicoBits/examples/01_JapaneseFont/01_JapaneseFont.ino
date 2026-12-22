#include <PicoBits.h>

void setup() {
  pb.begin();

  tft.fillScreen(TFT_BLACK);
  tft.setCursor(0, 8);
  tft.setTextColor(TFT_CYAN);
  tft.setFont(&fonts::lgfxJapanGothic_24);
  tft.println("PicoBits v2");

  tft.setTextColor(TFT_WHITE);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.println("LovyanGFXなら日本語が");
  tft.println("そのまま表示できます！");
  tft.println();

  tft.setTextColor(TFT_YELLOW);
  tft.setFont(&fonts::lgfxJapanMincho_16);
  tft.println("明朝体も標準内蔵です。");
  tft.println();

  tft.setTextColor(TFT_GREEN);
  tft.setFont(&fonts::lgfxJapanGothic_8);
  tft.println("8x8ドット風の小さい文字も表示可能です。");
}

void loop() {
}
