/**************************************************************************
 * 21_slide_puzzle for PicoBits（ラスコー洞窟壁画 15 スライドパズル）
 *
 * 約 17,000 年前の人類最古のビジュアル表現『ラスコー洞窟壁画（パブリックドメイン）』を
 * 240×240 液晶上で解く 4×4 スライドパズルです。
 *
 * 操作:
 *   ・十字キー      ：空きマスの隣のピースをスライド
 *   ・B ボタン長押し：完成見本（ラスコー壁画の原画）をチラ見する
 *   ・A ボタン      ：新しくシャッフルしてやり直し
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include "picture.h" // Lascaux Cave Painting (Public Domain, 240x240 RGB565)

const int h = 60, w = 60;
uint16_t fracImage[h][w];
uint16_t hMoveImage[h][2 * w];
uint16_t vMoveImage[2 * h][w];
const byte empty = 15;

byte screen[16];
bool showingPreview = false;

bool ChangeScreen(int dir) {
  int emptyPos = 15;
  for (int i = 0; i < 16; ++i) if (screen[i] == empty) emptyPos = i;
  if (dir == 1) {
    if (emptyPos > 11) return false;
    screen[emptyPos] = screen[emptyPos + 4];
    screen[emptyPos + 4] = empty;
  } else if (dir == 2) {
    if (emptyPos % 4 == 0) return false;
    screen[emptyPos] = screen[emptyPos - 1];
    screen[emptyPos - 1] = empty;
  } else if (dir == 3) {
    if (emptyPos < 4) return false;
    screen[emptyPos] = screen[emptyPos - 4];
    screen[emptyPos - 4] = empty;
  } else if (dir == 4) {
    if (emptyPos % 4 == 3) return false;
    screen[emptyPos] = screen[emptyPos + 1];
    screen[emptyPos + 1] = empty;
  } else {
    return false;
  }
  return true;
}

void drawAllTiles() {
  for (int k = 0; k < 16; ++k) {
    int tx = w * (k % 4);
    int ty = h * (k / 4);
    if (screen[k] == empty) {
      tft.fillRect(tx, ty, w, h, TFT_BLACK);
    } else {
      int srcRow = h * (screen[k] / 4);
      int srcCol = w * (screen[k] % 4);
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
          fracImage[i][j] = pgm_read_word(&picture[srcRow + i][srcCol + j]);
      tft.pushImage(tx, ty, w, h, fracImage[0]);
      tft.drawRect(tx, ty, w, h, 0x3186); // ピースの境界線を見やすく
    }
  }
}

void MoveImage(int dir) {
  int emptyPos = 15, imagePos = 0, imageNumber = 0;
  for (int i = 0; i < 16; ++i) if (screen[i] == empty) emptyPos = i;
  const int numAnimation = 5;

  for (int t = 0; t <= numAnimation; ++t) {
    if (dir == 1) {
      imagePos = emptyPos - 4;
      imageNumber = screen[imagePos];
      memset(vMoveImage, 0, sizeof(vMoveImage));
      int sy = h - (h / numAnimation) * t;
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
          vMoveImage[i + sy][j] = pgm_read_word(&picture[i + h * (imageNumber / 4)][j + w * (imageNumber % 4)]);
      tft.pushImage(w * (imagePos % 4), h * (imagePos / 4), w, 2 * h, vMoveImage[0]);
    } else if (dir == 2) {
      imagePos = emptyPos + 1;
      imageNumber = screen[imagePos];
      memset(hMoveImage, 0, sizeof(hMoveImage));
      int sx = (w / numAnimation) * t;
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
          hMoveImage[i][j + sx] = pgm_read_word(&picture[i + h * (imageNumber / 4)][j + w * (imageNumber % 4)]);
      tft.pushImage(w * (emptyPos % 4), h * (emptyPos / 4), 2 * w, h, hMoveImage[0]);
    } else if (dir == 3) {
      imagePos = emptyPos + 4;
      imageNumber = screen[imagePos];
      memset(vMoveImage, 0, sizeof(vMoveImage));
      int sy = (h / numAnimation) * t;
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
          vMoveImage[i + sy][j] = pgm_read_word(&picture[i + h * (imageNumber / 4)][j + w * (imageNumber % 4)]);
      tft.pushImage(w * (emptyPos % 4), h * (emptyPos / 4), w, 2 * h, vMoveImage[0]);
    } else if (dir == 4) {
      imagePos = emptyPos - 1;
      imageNumber = screen[imagePos];
      memset(hMoveImage, 0, sizeof(hMoveImage));
      int sx = w - (w / numAnimation) * t;
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
          hMoveImage[i][j + sx] = pgm_read_word(&picture[i + h * (imageNumber / 4)][j + w * (imageNumber % 4)]);
      tft.pushImage(w * (imagePos % 4), h * (imagePos / 4), 2 * w, h, hMoveImage[0]);
    }
  }
  tft.drawRect(w * (imagePos % 4), h * (imagePos / 4), w, h, 0x3186);
}

bool Push(int dir) {
  if (!ChangeScreen(dir)) return false;
  tone(PB_PIN_SPEAKER, 520, 20);
  MoveImage(dir);
  return true;
}

bool checkGameClear() {
  for (int i = 0; i < 15; i++) if (screen[i] != i) return false;
  return true;
}

void shuffleGame() {
  // 完成状態から合法手で 80 回シャッフル（必ず解ける配置を保証！）
  for (int i = 0; i < 16; ++i) screen[i] = i;
  int prev = 0;
  for (int i = 0; i < 80; ++i) {
    int d;
    do {
      d = random(1, 5); // 1..4 すべて均等に選ぶ
    } while ((prev == 1 && d == 3) || (prev == 3 && d == 1) ||
             (prev == 2 && d == 4) || (prev == 4 && d == 2) ||
             !ChangeScreen(d));
    prev = d;
  }
  drawAllTiles();
}

void showFullArtwork() {
  tft.pushImage(0, 0, 240, 240, &picture[0][0]);
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  randomSeed(micros());

  // 最初に完成図（ラスコー洞窟壁画）を 1.5 秒表示してからシャッフル開始！
  showFullArtwork();
  tft.fillRect(0, 212, 240, 28, 0x0000);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("ラスコー洞窟壁画 (B長押しで見本)", 120, 226);
  tft.setTextDatum(TL_DATUM);
  delay(1500);

  shuffleGame();
}

void loop() {
  pb.update();

  // B ボタン長押しで完成見本をチラ見！
  if (pb.isPressed(PB_BTN_B)) {
    if (!showingPreview) {
      showingPreview = true;
      showFullArtwork();
    }
    delay(20);
    return;
  } else if (showingPreview) {
    showingPreview = false;
    drawAllTiles();
  }

  if (pb.wasPressed(PB_BTN_A)) {
    tone(PB_PIN_SPEAKER, 360, 50);
    shuffleGame();
    return;
  }

  bool moved = false;
  if (pb.wasPressed(PB_BTN_UP))         moved = Push(1);
  else if (pb.wasPressed(PB_BTN_RIGHT)) moved = Push(2);
  else if (pb.wasPressed(PB_BTN_DOWN))  moved = Push(3);
  else if (pb.wasPressed(PB_BTN_LEFT))  moved = Push(4);

  if (moved && checkGameClear()) {
    const uint16_t fanfare[] = { 523, 659, 784, 1046 };
    for (uint16_t f : fanfare) { tone(PB_PIN_SPEAKER, f, 90); delay(110); }
    showFullArtwork();
    tft.fillRoundRect(30, 94, 180, 52, 8, TFT_BLACK);
    tft.drawRoundRect(30, 94, 180, 52, 8, TFT_YELLOW);
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("COMPLETE!!", 120, 112);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("Aボタンでもう一度", 120, 134);
    tft.setTextDatum(TL_DATUM);
    while (true) {
      pb.update();
      if (pb.wasPressed(PB_BTN_A)) break;
      delay(15);
    }
    shuffleGame();
  }
  delay(15);
}
