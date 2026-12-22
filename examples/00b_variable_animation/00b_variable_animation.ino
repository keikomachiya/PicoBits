/**************************************************************************
 * 00b_variable_animation for PicoBits（変数とアニメーション入門）
 *
 * 変数 x を少しずつ増やし、画面の端に当たったら向きを反転して
 * 円が左右に跳ね返るアニメーションです。
 * dx の値や円の色・大きさを変えて動きの違いを試してみましょう。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

int x = 120;      // 円の横位置（X座標）
int y = 120;      // 円の縦位置（Y座標）
int r = 15;       // 円の半径
int dx = 2;       // 1回あたりに進む距離（＋で右、−で左）

void setup() {
  pb.begin();
  tft.fillScreen(TFT_BLACK);
}

void loop() {
  tft.fillCircle(x, y, r, TFT_BLACK); // 前の円を黒で消す

  x = x + dx;                         // 座標を進める
  if (x <= r || x >= 240 - r) {       // 左右の端に当たったら
    dx = -dx;                         // 進む向きを反転する
  }

  tft.fillCircle(x, y, r, TFT_CYAN);  // 新しい位置に円を描く
  delay(16);                          // 約60fpsの間隔で待つ
}
