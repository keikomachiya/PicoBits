/**************************************************************************
 * 00a_hello_draw for PicoBits（最小の描画入門）
 *
 * setup() だけを使い、画面を塗りつぶして
 * 「円・四角・文字」を 1 つずつ描く最小サンプルです。
 * 数字（座標・大きさ・色）を 1 つ変えて、画面がどう変わるか試してみましょう。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

void setup() {
  pb.begin();                   // 画面とボタンを初期化 (240x240)
  tft.fillScreen(TFT_BLACK);    // 画面を黒で塗りつぶす

  tft.fillCircle(120, 90, 40, TFT_CYAN);     // 円を描く (中心X, Y, 半径, 色)
  tft.fillRect(70, 150, 100, 36, TFT_YELLOW); // 四角を描く (左上X, Y, 幅, 高さ, 色)

  tft.setTextColor(TFT_BLACK);  // 文字色を設定
  tft.setTextSize(2);           // 文字サイズを2倍にする
  tft.setCursor(84, 160);       // 文字を描き始める位置
  tft.print("HELLO!");          // 文字を表示

  tft.setTextColor(TFT_WHITE);
  tft.setCursor(36, 205);
  tft.print("PicoBits!");
}

void loop() {
  // 今回は動かさないので空のまま
}
