/**************************************************************************
 * 00c_if_button for PicoBits（条件分岐 if とボタン入門）
 *
 * if 文を使って、ボタンを押しているかどうかで画面の色と文字を切り替えます。
 *   ・A ボタン：シアン色の画面と「A ON!」を表示
 *   ・B ボタン：ピンク色の画面と「B ON!」を表示
 *   ・離す    ：黒い画面と「PUSH A / B」を表示
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

int lastState = -1; // 前回の状態を覚える変数（描き直しのチラつき防止）

void setup() {
  pb.begin();
  tft.setTextSize(3);
}

void loop() {
  pb.update(); // ボタンの状態を読み取る

  int state = 0; // 0:離している, 1:Aボタン, 2:Bボタン
  if (pb.btnA()) {
    state = 1;
  } else if (pb.btnB()) {
    state = 2;
  }

  if (state != lastState) { // 状態が変わった時だけ描き直す
    lastState = state;
    if (state == 1) {
      tft.fillScreen(TFT_CYAN);
      tft.setTextColor(TFT_BLACK);
      tft.setCursor(70, 108);
      tft.print("A ON!");
    } else if (state == 2) {
      tft.fillScreen(TFT_MAGENTA);
      tft.setTextColor(TFT_WHITE);
      tft.setCursor(70, 108);
      tft.print("B ON!");
    } else {
      tft.fillScreen(TFT_BLACK);
      tft.setTextColor(TFT_WHITE);
      tft.setCursor(30, 108);
      tft.print("PUSH A / B");
    }
  }
  delay(20);
}
