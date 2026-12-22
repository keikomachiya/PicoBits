/**************************************************************************
 * 00d_for_pattern for PicoBits（繰り返し for とパターン入門）
 *
 * for 文を使って、縦ストライプ・市松格子・同心円の幾何学パターンを描きます。
 * A ボタンを押すたびに 3 種類のパターンが切り替わります。
 * step（間隔）の値を変えて表現の違いを試してみましょう。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

int mode = 0;

void drawPattern(int m) {
  tft.fillScreen(TFT_BLACK);
  if (m == 0) {
    // 縦ストライプ
    for (int x = 0; x < 240; x += 20) {
      tft.fillRect(x, 0, 10, 240, TFT_CYAN);
    }
  } else if (m == 1) {
    // 市松格子（二重 for 文）
    for (int y = 0; y < 240; y += 30) {
      for (int x = 0; x < 240; x += 30) {
        if (((x / 30) + (y / 30)) % 2 == 0) {
          tft.fillRect(x, y, 30, 30, TFT_YELLOW);
        }
      }
    }
  } else {
    // 同心円
    for (int r = 110; r >= 10; r -= 12) {
      tft.drawCircle(120, 120, r, TFT_MAGENTA);
    }
  }
}

void setup() {
  pb.begin();
  drawPattern(mode);
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_A)) {
    mode = (mode + 1) % 3; // 0 -> 1 -> 2 -> 0
    drawPattern(mode);
  }
  delay(20);
}
