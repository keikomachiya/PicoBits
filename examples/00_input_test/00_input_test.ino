/**************************************************************************
 * 00_input_test for PicoBits
 *
 * PicoBits のボタン（A・B）および 5 方向ジョイスティック（上・下・左・右・中央押込）の
 * 入力を画面とシリアルモニタでリアルタイムに確認する最初のテストプログラムです。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

String lastLabel = "";

void drawButtonIndicator(int cx, int cy, int r, const char* label, bool pressed, uint16_t activeColor) {
  uint16_t fill = pressed ? activeColor : 0x2104;
  uint16_t border = pressed ? TFT_WHITE : TFT_DARKGREY;
  uint16_t textCol = pressed ? TFT_BLACK : TFT_LIGHTGREY;
  tft.fillCircle(cx, cy, r, fill);
  tft.drawCircle(cx, cy, r, border);
  tft.setFont(&fonts::Font2);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(textCol, fill);
  tft.drawString(label, cx, cy);
}

void drawUI() {
  tft.fillScreen(TFT_BLACK);

  // ヘッダ案内（起動直後でも動作中であることが一目で分かるように）
  tft.fillRect(0, 0, 240, 34, 0x0843);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_CYAN, 0x0843);
  tft.drawString("PicoBits 入力テスト", 120, 17);

  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("ボタンや十字キーを押してください", 120, 50);

  // 状態表示枠
  tft.drawRoundRect(16, 178, 208, 48, 8, TFT_DARKGREY);
  tft.setTextDatum(TL_DATUM);
}

void showStatus(const char* text, uint16_t color) {
  if (lastLabel == text) return;
  lastLabel = text;
  tft.fillRoundRect(18, 180, 204, 44, 6, TFT_BLACK);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(text, 120, 202);
  tft.setTextDatum(TL_DATUM);
  Serial.println(text);
}

void setup() {
  Serial.begin(115200);
  pb.begin();  // LCD（240x240）・バックライト・全ボタンを一括初期化
  drawUI();
  showStatus("待機中 (ボタンを押す)", TFT_LIGHTGREY);
}

void loop() {
  pb.update();

  bool u = pb.isPressed(PB_BTN_UP);
  bool d = pb.isPressed(PB_BTN_DOWN);
  bool l = pb.isPressed(PB_BTN_LEFT);
  bool r = pb.isPressed(PB_BTN_RIGHT);
  bool c = pb.isPressed(PB_BTN_CENTER);
  bool a = pb.isPressed(PB_BTN_A);
  bool b = pb.isPressed(PB_BTN_B);

  // 左側：ジョイスティック 5 方向インジケータ
  drawButtonIndicator(68,  86, 15, "U", u, TFT_CYAN);
  drawButtonIndicator(68, 148, 15, "D", d, TFT_CYAN);
  drawButtonIndicator(37, 117, 15, "L", l, TFT_CYAN);
  drawButtonIndicator(99, 117, 15, "R", r, TFT_CYAN);
  drawButtonIndicator(68, 117, 13, "C", c, TFT_YELLOW);

  // 右側：A / B ボタン（高コントラストで見やすく表示）
  drawButtonIndicator(164, 134, 22, "B", b, TFT_MAGENTA);
  drawButtonIndicator(204, 100, 22, "A", a, TFT_GREEN);

  if (a)      showStatus("A ボタン ON", TFT_GREEN);
  else if (b) showStatus("B ボタン ON", TFT_MAGENTA);
  else if (c) showStatus("中央 (CTRL) ON", TFT_YELLOW);
  else if (u) showStatus("ジョイスティック: 上", TFT_CYAN);
  else if (d) showStatus("ジョイスティック: 下", TFT_CYAN);
  else if (l) showStatus("ジョイスティック: 左", TFT_CYAN);
  else if (r) showStatus("ジョイスティック: 右", TFT_CYAN);
  else        showStatus("待機中 (ボタンを押す)", TFT_LIGHTGREY);

  delay(20);
}
