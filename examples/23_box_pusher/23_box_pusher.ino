/*
 * 23_box_pusher for PicoBits (オリジナル荷物運搬パズル)
 *
 * ・240×240 液晶にぴったり収まる 10×8 タイル（24×24 px）構成のパズルゲームです。
 * ・全 6 ステージのオリジナル問題を搭載し、すべての箱を星マークのゴールへ運ぶとクリアです。
 * ・操作：ジョイスティックで移動／箱を押す、Aボタンでステージやり直し、Bボタンで次ステージへ切替。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 */
#include <PicoBits.h>
#include <Picosso.h>

static constexpr int COLS = 10;
static constexpr int ROWS = 8;
static constexpr int TILE = 24;   // 10*24=240, 8*24=192
static constexpr int OFF_Y = 32;  // 上部32pxをHUD領域に確保

// マップ記号: '#'=壁, ' '=床, '.'=ゴール, '$'=箱, '*'=ゴール上の箱, '@'=プレイヤー
static constexpr int NUM_STAGES = 6;
static const char* STAGES[NUM_STAGES][ROWS] = {
  // Stage 1: 基本（2箱をまっすぐ押す）
  {
    "##########",
    "#        #",
    "#  @ $ . #",
    "#        #",
    "#    $ . #",
    "#        #",
    "#        #",
    "##########",
  },
  // Stage 2: 折り返し運搬
  {
    "##########",
    "#   #    #",
    "# @ $  . #",
    "#  ##    #",
    "#  $  .  #",
    "#   #    #",
    "#        #",
    "##########",
  },
  // Stage 3: 十字の倉庫
  {
    "##########",
    "#   .    #",
    "#   $    #",
    "# . $@$. #",
    "#   $    #",
    "#   .    #",
    "#        #",
    "##########",
  },
  // Stage 4: 中央ピラー回り込み
  {
    "##########",
    "#        #",
    "# .#  #. #",
    "#  $  $  #",
    "#    @   #",
    "#  #  #  #",
    "#        #",
    "##########",
  },
  // Stage 5: 3箱の連続運搬
  {
    "##########",
    "#   ...  #",
    "#  #   # #",
    "#  $ $ $ #",
    "#    @   #",
    "#  #   # #",
    "#        #",
    "##########",
  },
  // Stage 6: 2部屋と通路
  {
    "##########",
    "#    #   #",
    "# ..     #",
    "#   ##   #",
    "#  $  $@ #",
    "#    $   #",
    "#   .    #",
    "##########",
  },
};

uint8_t baseGrid[ROWS][COLS]; // 0:床, 1:壁, 2:ゴール
bool    boxGrid[ROWS][COLS];
int     playerX = 1, playerY = 1;
int     currentStage = 0;
int     moves = 0;

void drawTile(int x, int y) {
  int px = x * TILE;
  int py = OFF_Y + y * TILE;
  uint8_t cell = baseGrid[y][x];

  if (cell == 1) {
    // レンガ調の壁タイル
    tft.fillRect(px, py, TILE, TILE, 0x3A2B);
    tft.drawRect(px, py, TILE, TILE, 0x18E3);
    tft.drawFastHLine(px + 1, py + 12, TILE - 2, 0x18E3);
    tft.drawFastVLine(px + 12, py + 1, 11, 0x18E3);
    tft.drawFastVLine(px + 6, py + 13, 10, 0x18E3);
    return;
  }

  // 床タイル
  tft.fillRect(px, py, TILE, TILE, 0x18E5);
  tft.drawRect(px, py, TILE, TILE, 0x2147);

  // ゴールマーク
  if (cell == 2) {
    tft.fillCircle(px + 12, py + 12, 5, 0x07FF);
    tft.drawCircle(px + 12, py + 12, 7, TFT_WHITE);
  }

  // 箱
  if (boxGrid[y][x]) {
    uint16_t boxCol = (cell == 2) ? 0x2E8B : 0xD462; // ゴール上はエメラルド、通常は木箱色
    uint16_t rimCol = (cell == 2) ? 0xAFE5 : 0xFDE0;
    tft.fillRoundRect(px + 2, py + 2, TILE - 4, TILE - 4, 3, boxCol);
    tft.drawRoundRect(px + 2, py + 2, TILE - 4, TILE - 4, 3, rimCol);
    tft.drawLine(px + 5, py + 5, px + TILE - 6, py + TILE - 6, rimCol);
    tft.drawLine(px + TILE - 6, py + 5, px + 5, py + TILE - 6, rimCol);
  }

  // プレイヤー（統一マスコット『ピコッソ』）
  if (x == playerX && y == playerY) {
    int sx = px + 4;
    int sy = py + 4;
    const uint16_t* spr = (moves % 2 == 0) ? PICOSSO_WALK1 : PICOSSO_WALK3;
    for (int row = 0; row < 16; row++) {
      for (int col = 0; col < 16; col++) {
        uint16_t c = pgm_read_word(&spr[row * 16 + col]);
        if (c != 0x0000) tft.drawPixel(sx + col, sy + row, c);
      }
    }
  }
}

void drawHud() {
  tft.fillRect(0, 0, 240, OFF_Y, TFT_BLACK);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(8, 3);
  tft.printf("STAGE %d/%d", currentStage + 1, NUM_STAGES);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(132, 3);
  tft.printf("MOVES: %d", moves);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setCursor(8, 18);
  tft.print("A:やり直し  B:次ステージ");
}

void loadStage(int idx) {
  currentStage = (idx + NUM_STAGES) % NUM_STAGES;
  moves = 0;
  bool playerSet = false;
  for (int y = 0; y < ROWS; y++) {
    for (int x = 0; x < COLS; x++) {
      char c = STAGES[currentStage][y][x];
      baseGrid[y][x] = 0;
      boxGrid[y][x] = false;
      if (c == '#') baseGrid[y][x] = 1;
      else if (c == '.') baseGrid[y][x] = 2;
      else if (c == '$') boxGrid[y][x] = true;
      else if (c == '*') { baseGrid[y][x] = 2; boxGrid[y][x] = true; }
      else if (c == '@' && !playerSet) { playerX = x; playerY = y; playerSet = true; }
    }
  }
  tft.fillScreen(TFT_BLACK);
  drawHud();
  for (int y = 0; y < ROWS; y++) {
    for (int x = 0; x < COLS; x++) {
      drawTile(x, y);
    }
  }
}

bool checkClear() {
  for (int y = 0; y < ROWS; y++) {
    for (int x = 0; x < COLS; x++) {
      if (baseGrid[y][x] == 2 && !boxGrid[y][x]) return false;
    }
  }
  return true;
}

void tryMove(int dx, int dy) {
  int nx = playerX + dx;
  int ny = playerY + dy;
  if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) return;
  if (baseGrid[ny][nx] == 1) return;

  if (boxGrid[ny][nx]) {
    int bx = nx + dx;
    int by = ny + dy;
    if (bx < 0 || bx >= COLS || by < 0 || by >= ROWS) return;
    if (baseGrid[by][bx] == 1 || boxGrid[by][bx]) return;
    // 箱を押す
    boxGrid[ny][nx] = false;
    boxGrid[by][bx] = true;
    int oldX = playerX, oldY = playerY;
    playerX = nx; playerY = ny;
    moves++;
    drawTile(oldX, oldY);
    drawTile(playerX, playerY);
    drawTile(bx, by);
    tone(PB_PIN_SPEAKER, (baseGrid[by][bx] == 2) ? 880 : 420, 35);
  } else {
    int oldX = playerX, oldY = playerY;
    playerX = nx; playerY = ny;
    moves++;
    drawTile(oldX, oldY);
    drawTile(playerX, playerY);
    tone(PB_PIN_SPEAKER, 280, 15);
  }
  drawHud();

  if (checkClear()) {
    const uint16_t fanfare[] = { 523, 659, 784, 1046 };
    for (uint16_t f : fanfare) { tone(PB_PIN_SPEAKER, f, 90); delay(110); }
    tft.fillRoundRect(30, 96, 180, 54, 8, TFT_BLACK);
    tft.drawRoundRect(30, 96, 180, 54, 8, TFT_GREEN);
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("STAGE CLEAR!", 120, 114);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("Aボタンで次へ", 120, 136);
    tft.setTextDatum(TL_DATUM);
    while (true) {
      pb.update();
      if (pb.wasPressed(PB_BTN_A)) break;
      delay(15);
    }
    loadStage(currentStage + 1);
  }
}

void setup() {
  pb.begin();
  loadStage(0);
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_UP))    tryMove(0, -1);
  if (pb.wasPressed(PB_BTN_DOWN))  tryMove(0,  1);
  if (pb.wasPressed(PB_BTN_LEFT))  tryMove(-1, 0);
  if (pb.wasPressed(PB_BTN_RIGHT)) tryMove(1,  0);
  if (pb.wasPressed(PB_BTN_A)) {
    tone(PB_PIN_SPEAKER, 220, 60);
    loadStage(currentStage);
  }
  if (pb.wasPressed(PB_BTN_B)) {
    tone(PB_PIN_SPEAKER, 520, 40);
    loadStage(currentStage + 1);
  }
  delay(15);
}
