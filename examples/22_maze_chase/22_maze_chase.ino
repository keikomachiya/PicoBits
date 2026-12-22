/*
 * 22_maze_chase for PicoBits (オリジナル迷路ドットイートゲーム)
 *
 * ・240×240 液晶に最適化した 15×15 タイル構成のオリジナル迷路アクションです。
 * ・局所差分更新（移動したタイルのみ再描画）によりちらつきのない快適な動作を実現します。
 * ・操作：ジョイスティック（上下左右）で移動、Aボタンでスタート／リトライ。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 */
#include <PicoBits.h>
#include <Picosso.h>

static constexpr int TILE = 15;       // 15x15 px/tile -> 225x225 px grid
static constexpr int COLS = 15;
static constexpr int ROWS = 15;
static constexpr int OFF_X = 7;       // (240 - 225) / 2
static constexpr int OFF_Y = 15;      // 上部15pxをスコア・残機HUDに確保

static constexpr uint16_t COL_BG     = 0x0842; // 深い紺
static constexpr uint16_t COL_WALL   = 0x1B9F; // ネオンブルー
static constexpr uint16_t COL_WALL_I = 0x09CE; // 壁内側
static constexpr uint16_t COL_DOT    = 0xFFE8; // ドット黄白
static constexpr uint16_t COL_POWER  = 0x07FF; // パワークリスタル（シアン）
static constexpr uint16_t COL_HERO   = 0xFFE0; // 自機（ゴールド）

// オリジナル迷路テンプレート（#:壁, .:ドット, o:パワークリスタル, ' ':空白）
static const char* BASE_MAP[ROWS] = {
  "###############",
  "#o.....#.....o#",
  "#.###..#..###.#",
  "#.#.........#.#",
  "#.#.##...##.#.#",
  "#.....###.....#",
  "###.#.....#.###",
  "....#.   .#....",
  "###.#.###.#.###",
  "#......#......#",
  "#.##.#.#.#.##.#",
  "#o...#...#...o#",
  "#.####.#.####.#",
  "#.............#",
  "###############",
};

uint8_t maze[ROWS][COLS]; // 0:空, 1:壁, 2:ドット, 3:パワー
int totalDots = 0;

struct Entity {
  int8_t x, y;
  int8_t dx, dy;
  int8_t nextDx, nextDy;
  uint16_t color;
};

Entity hero;
Entity bots[3];
const uint16_t BOT_COLORS[3] = { 0xF948, 0xF81F, 0x07EC }; // コーラル、マゼンタ、ミント

uint32_t score = 0;
uint8_t  lives = 3;
uint8_t  stage = 1;
int      powerTimer = 0;
bool     mouthOpen = true;
unsigned long lastTickMs = 0;
int      botTickDiv = 0;

bool isWall(int x, int y) {
  if (y < 0 || y >= ROWS) return true;
  if (x < 0 || x >= COLS) return false; // 横ワープ通路
  return maze[y][x] == 1;
}

void drawTile(int x, int y) {
  if (x < 0 || x >= COLS || y < 0 || y >= ROWS) return;
  int px = OFF_X + x * TILE;
  int py = OFF_Y + y * TILE;
  uint8_t cell = maze[y][x];
  if (cell == 1) {
    tft.fillRect(px, py, TILE, TILE, COL_WALL_I);
    tft.drawRect(px + 1, py + 1, TILE - 2, TILE - 2, COL_WALL);
  } else {
    tft.fillRect(px, py, TILE, TILE, COL_BG);
    if (cell == 2) {
      tft.fillCircle(px + TILE / 2, py + TILE / 2, 2, COL_DOT);
    } else if (cell == 3) {
      tft.fillCircle(px + TILE / 2, py + TILE / 2, 4, COL_POWER);
      tft.drawCircle(px + TILE / 2, py + TILE / 2, 5, TFT_WHITE);
    }
  }
}

void drawSprite15(int x, int y, const uint16_t* spr, uint16_t tintOverride = 0) {
  int px = OFF_X + x * TILE;
  int py = OFF_Y + y * TILE;
  for (int row = 0; row < 15; row++) {
    for (int col = 0; col < 15; col++) {
      uint16_t c = pgm_read_word(&spr[row * 16 + col]);
      if (c != 0x0000) {
        tft.drawPixel(px + col, py + row, tintOverride ? tintOverride : c);
      }
    }
  }
}

void drawHero() {
  // ピコッソが歩く4コマアニメを迷路内で表示！
  const uint16_t* spr = mouthOpen ? PICOSSO_WALK0 : PICOSSO_WALK2;
  drawSprite15(hero.x, hero.y, spr);
}

void drawBot(const Entity& b) {
  // 追跡ライバル：ピコダリ（パワー中はシアン点滅で弱体化！）
  if (powerTimer > 0) {
    uint16_t flash = (powerTimer < 12 && (powerTimer % 2 == 0)) ? TFT_WHITE : 0x05FF;
    drawSprite15(b.x, b.y, PICODALI_IDLE, flash);
  } else {
    drawSprite15(b.x, b.y, PICODALI_IDLE);
  }
}

void drawHud() {
  tft.fillRect(0, 0, 240, OFF_Y, TFT_BLACK);
  tft.setFont(&fonts::Font0);
  tft.setTextSize(1);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(6, 4);
  tft.printf("SCORE:%lu", (unsigned long)score);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(108, 4);
  tft.printf("ST:%u", stage);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setCursor(168, 4);
  tft.printf("LIVES:%u", lives);
}

void resetPositions() {
  hero = { 7, 13, 1, 0, 1, 0, COL_HERO };
  bots[0] = { 6, 7,  1, 0, 0, 0, BOT_COLORS[0] };
  bots[1] = { 7, 7,  0, -1, 0, 0, BOT_COLORS[1] };
  bots[2] = { 8, 7, -1, 0, 0, 0, BOT_COLORS[2] };
  powerTimer = 0;
}

void loadStage() {
  totalDots = 0;
  for (int y = 0; y < ROWS; y++) {
    for (int x = 0; x < COLS; x++) {
      char c = BASE_MAP[y][x];
      if (c == '#') maze[y][x] = 1;
      else if (c == '.') { maze[y][x] = 2; totalDots++; }
      else if (c == 'o') { maze[y][x] = 3; totalDots++; }
      else maze[y][x] = 0;
    }
  }
  resetPositions();
  tft.fillScreen(TFT_BLACK);
  drawHud();
  for (int y = 0; y < ROWS; y++) {
    for (int x = 0; x < COLS; x++) {
      drawTile(x, y);
    }
  }
  drawHero();
  for (int i = 0; i < 3; i++) drawBot(bots[i]);
}

void showBanner(const char* title, const char* sub, uint16_t color) {
  tft.fillRoundRect(24, 86, 192, 68, 8, TFT_BLACK);
  tft.drawRoundRect(24, 86, 192, 68, 8, color);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(color, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(title, 120, 108);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(sub, 120, 134);
  tft.setTextDatum(TL_DATUM);
}

void waitPressA() {
  while (true) {
    pb.update();
    if (pb.wasPressed(PB_BTN_A)) break;
    delay(15);
  }
}

void moveBot(Entity& b) {
  const int8_t dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
  int8_t bestDx = b.dx, bestDy = b.dy;
  int bestScore = (powerTimer > 0) ? -9999 : 9999;
  int validCount = 0;
  int8_t validDirs[4][2];

  for (int d = 0; d < 4; d++) {
    int8_t ndx = dirs[d][0], ndy = dirs[d][1];
    // なるべく直前の逆戻りを避ける
    if (ndx == -b.dx && ndy == -b.dy) continue;
    int nx = (b.x + ndx + COLS) % COLS;
    int ny = b.y + ndy;
    if (!isWall(nx, ny)) {
      validDirs[validCount][0] = ndx;
      validDirs[validCount][1] = ndy;
      validCount++;
      int dist = abs(nx - hero.x) + abs(ny - hero.y);
      if (powerTimer > 0) {
        if (dist > bestScore) { bestScore = dist; bestDx = ndx; bestDy = ndy; }
      } else {
        if (dist < bestScore) { bestScore = dist; bestDx = ndx; bestDy = ndy; }
      }
    }
  }

  if (validCount == 0) {
    bestDx = -b.dx; bestDy = -b.dy;
  } else if (random(100) < 30) {
    int r = random(validCount);
    bestDx = validDirs[r][0];
    bestDy = validDirs[r][1];
  }

  b.dx = bestDx;
  b.dy = bestDy;
  int nx = (b.x + b.dx + COLS) % COLS;
  int ny = b.y + b.dy;
  if (!isWall(nx, ny)) {
    b.x = nx;
    b.y = ny;
  }
}

void setup() {
  pb.begin();
  randomSeed(micros());
  tft.fillScreen(COL_BG);
  showBanner("MAZE CHASE", "Aボタンでスタート", TFT_YELLOW);
  waitPressA();
  score = 0; lives = 3; stage = 1;
  loadStage();
}

void loop() {
  pb.update();
  if (pb.isPressed(PB_BTN_UP))    { hero.nextDx = 0;  hero.nextDy = -1; }
  if (pb.isPressed(PB_BTN_DOWN))  { hero.nextDx = 0;  hero.nextDy =  1; }
  if (pb.isPressed(PB_BTN_LEFT))  { hero.nextDx = -1; hero.nextDy =  0; }
  if (pb.isPressed(PB_BTN_RIGHT)) { hero.nextDx =  1; hero.nextDy =  0; }

  unsigned long interval = max(110UL, 175UL - (unsigned long)(stage - 1) * 12UL);
  if (millis() - lastTickMs < interval) {
    delay(5);
    return;
  }
  lastTickMs = millis();

  // 1. 移動前のタイルを差分消去
  drawTile(hero.x, hero.y);
  for (int i = 0; i < 3; i++) drawTile(bots[i].x, bots[i].y);

  // 2. 自機移動（予約方向が通れるなら即座に方向転換）
  int tx = (hero.x + hero.nextDx + COLS) % COLS;
  int ty = hero.y + hero.nextDy;
  if (!isWall(tx, ty)) {
    hero.dx = hero.nextDx;
    hero.dy = hero.nextDy;
  }
  int nx = (hero.x + hero.dx + COLS) % COLS;
  int ny = hero.y + hero.dy;
  if (!isWall(nx, ny)) {
    hero.x = nx;
    hero.y = ny;
  }
  mouthOpen = !mouthOpen;

  // ドット・パワークリスタル取得
  if (maze[hero.y][hero.x] == 2) {
    maze[hero.y][hero.x] = 0;
    score += 10;
    totalDots--;
    tone(PB_PIN_SPEAKER, 680, 18);
    drawHud();
  } else if (maze[hero.y][hero.x] == 3) {
    maze[hero.y][hero.x] = 0;
    score += 50;
    totalDots--;
    powerTimer = 42;
    tone(PB_PIN_SPEAKER, 1046, 80);
    drawHud();
  }

  // 3. 追跡ボット移動（パワー中は少し遅くなる）
  botTickDiv++;
  bool moveBotsNow = (powerTimer == 0) || (botTickDiv % 2 == 0);
  if (powerTimer > 0) powerTimer--;

  for (int i = 0; i < 3; i++) {
    // 移動前判定
    bool hit = (bots[i].x == hero.x && bots[i].y == hero.y);
    if (!hit && moveBotsNow) {
      moveBot(bots[i]);
      hit = (bots[i].x == hero.x && bots[i].y == hero.y);
    }
    if (hit) {
      if (powerTimer > 0) {
        score += 200;
        tone(PB_PIN_SPEAKER, 1320, 90);
        bots[i].x = 7; bots[i].y = 7;
        drawHud();
      } else {
        tone(PB_PIN_SPEAKER, 180, 260);
        lives--;
        drawHud();
        delay(500);
        if (lives == 0) {
          showBanner("GAME OVER", "Aボタンでもう一度", TFT_RED);
          waitPressA();
          score = 0; lives = 3; stage = 1;
          loadStage();
          return;
        } else {
          drawTile(hero.x, hero.y);
          for (int k = 0; k < 3; k++) drawTile(bots[k].x, bots[k].y);
          resetPositions();
          break;
        }
      }
    }
  }

  // 4. 新位置を描画
  drawHero();
  for (int i = 0; i < 3; i++) drawBot(bots[i]);

  // ステージクリア判定
  if (totalDots <= 0) {
    const uint16_t fanfare[] = { 523, 659, 784, 1046 };
    for (uint16_t f : fanfare) { tone(PB_PIN_SPEAKER, f, 90); delay(110); }
    stage++;
    showBanner("STAGE CLEAR!", "Aボタンで次のステージ", TFT_GREEN);
    waitPressA();
    loadStage();
  }
}
