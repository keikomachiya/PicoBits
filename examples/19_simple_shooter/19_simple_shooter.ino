/**************************************************************************
 * 19_simple_shooter for PicoBits（入門用・シンプル カラーシューティング）
 *
 * 構造体（struct）と配列だけを使い、約 180 行で見通しよく書かれた
 * カラー版エイリアンシューターの入門ミニ構成です。
 * 敵の数・スピード・弾の色・スコアなどを書き換えて、自分だけのゲームに改造してみましょう！
 *
 * 操作:
 *   ・十字キー 左右 ：自機を移動
 *   ・A ボタン      ：レーザー発射（リトライも A ボタン）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

LGFX_Sprite canvas(&tft);

struct Bullet {
  int x, y;
  bool active;
};

struct Enemy {
  int x, y;
  bool alive;
  uint16_t color;
};

static constexpr int COLS = 5;
static constexpr int ROWS = 3;
Enemy enemies[ROWS][COLS];
Bullet playerBullet = { 0, 0, false };
Bullet enemyBullet  = { 0, 0, false };

int playerX = 120;
int enemyDir = 2;
int score = 0;
int lives = 3;
int stage = 1;
bool animToggle = false;
unsigned long lastAnimMs = 0;

void resetWave() {
  const uint16_t rowCols[ROWS] = { TFT_MAGENTA, TFT_CYAN, TFT_GREEN };
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      enemies[r][c] = { 34 + c * 38, 42 + r * 26, true, rowCols[r] };
    }
  }
  enemyDir = 2 + min(stage - 1, 3);
  playerBullet.active = false;
  enemyBullet.active  = false;
}

void drawAlien(int x, int y, uint16_t col, bool frame) {
  // シンプルな図形だけでかわいいピクセルエイリアンを描く！
  canvas.fillRoundRect(x - 10, y - 6, 20, 11, 3, col);
  canvas.fillRect(x - 6, y - 3, 4, 4, TFT_BLACK); // 左目
  canvas.fillRect(x + 2, y - 3, 4, 4, TFT_BLACK); // 右目
  if (frame) {
    canvas.fillRect(x - 10, y + 5, 4, 4, col);
    canvas.fillRect(x + 6,  y + 5, 4, 4, col);
  } else {
    canvas.fillRect(x - 5, y + 5, 4, 4, col);
    canvas.fillRect(x + 1, y + 5, 4, 4, col);
  }
}

void showOverlay(const char* title, const char* sub, uint16_t col) {
  canvas.fillRoundRect(24, 90, 192, 64, 8, 0x0842);
  canvas.drawRoundRect(24, 90, 192, 64, 8, col);
  canvas.setFont(&fonts::lgfxJapanGothic_16);
  canvas.setTextDatum(MC_DATUM);
  canvas.setTextColor(col, 0x0842);
  canvas.drawString(title, 120, 112);
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(TFT_WHITE, 0x0842);
  canvas.drawString(sub, 120, 136);
  canvas.setTextDatum(TL_DATUM);
  canvas.pushSprite(0, 0);

  while (true) {
    pb.update();
    if (pb.wasPressed(PB_BTN_A)) break;
    delay(15);
  }
}

void setup() {
  pb.begin();
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  resetWave();
  showOverlay("SIMPLE SHOOTER", "Aボタンでスタート！", TFT_CYAN);
}

void loop() {
  pb.update();

  // 1) 自機操作
  if (pb.isPressed(PB_BTN_LEFT))  playerX = max(18, playerX - 4);
  if (pb.isPressed(PB_BTN_RIGHT)) playerX = min(222, playerX + 4);
  if (pb.wasPressed(PB_BTN_A) && !playerBullet.active) {
    playerBullet = { playerX, 206, true };
    tone(PB_PIN_SPEAKER, 1100, 35);
  }

  // 2) 自機レーザー移動と敵との当たり判定
  if (playerBullet.active) {
    playerBullet.y -= 8;
    if (playerBullet.y < 24) playerBullet.active = false;
  }

  bool hitEdge = false;
  int aliveCount = 0;
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      if (!enemies[r][c].alive) continue;
      aliveCount++;
      enemies[r][c].x += enemyDir;
      if (enemies[r][c].x < 18 || enemies[r][c].x > 222) hitEdge = true;

      if (playerBullet.active &&
          abs(playerBullet.x - enemies[r][c].x) < 12 &&
          abs(playerBullet.y - enemies[r][c].y) < 10) {
        enemies[r][c].alive = false;
        playerBullet.active = false;
        score += 100;
        tone(PB_PIN_SPEAKER, 300, 55);
      }
    }
  }
  if (hitEdge) {
    enemyDir = -enemyDir;
    for (int r = 0; r < ROWS; r++)
      for (int c = 0; c < COLS; c++)
        if (enemies[r][c].alive) enemies[r][c].y += 10;
  }

  // 3) 敵弾のランダム発射と自機ヒット判定
  if (!enemyBullet.active && aliveCount > 0 && random(25) == 0) {
    int rr = random(ROWS), cc = random(COLS);
    if (enemies[rr][cc].alive) {
      enemyBullet = { enemies[rr][cc].x, enemies[rr][cc].y + 8, true };
    }
  }
  if (enemyBullet.active) {
    enemyBullet.y += 4 + min(stage, 3);
    if (enemyBullet.y > 236) enemyBullet.active = false;
    else if (abs(enemyBullet.x - playerX) < 12 && abs(enemyBullet.y - 216) < 10) {
      enemyBullet.active = false;
      lives--;
      tone(PB_PIN_SPEAKER, 140, 180);
      if (lives <= 0) {
        showOverlay("GAME OVER", "Aボタンでもう一度", TFT_RED);
        score = 0; lives = 3; stage = 1;
        resetWave();
        return;
      }
    }
  }

  // 4) クリア／侵略チェック
  if (aliveCount == 0) {
    tone(PB_PIN_SPEAKER, 880, 120); delay(130); tone(PB_PIN_SPEAKER, 1175, 180);
    stage++;
    showOverlay("STAGE CLEAR!", "Aボタンで次のステージ", TFT_GREEN);
    resetWave();
    return;
  }

  if (millis() - lastAnimMs > 280) {
    lastAnimMs = millis();
    animToggle = !animToggle;
  }

  // 5) 画面描画（オフスクリーン一括転送）
  canvas.fillSprite(0x0008);
  // HUD
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_WHITE, 0x0008);
  canvas.setCursor(6, 4);
  canvas.printf("SCORE:%05d  ST:%d  LIFE:%d", score, stage, lives);
  canvas.drawFastHLine(0, 22, 240, 0x2945);

  // 敵・弾・自機
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      if (enemies[r][c].alive) {
        drawAlien(enemies[r][c].x, enemies[r][c].y, enemies[r][c].color, animToggle);
        if (enemies[r][c].y >= 202) {
          showOverlay("INVADED!", "Aボタンでもう一度", TFT_RED);
          score = 0; lives = 3; stage = 1;
          resetWave();
          return;
        }
      }
    }
  }
  if (playerBullet.active) canvas.fillRect(playerBullet.x - 1, playerBullet.y - 5, 3, 10, TFT_YELLOW);
  if (enemyBullet.active)  canvas.fillCircle(enemyBullet.x, enemyBullet.y, 3, TFT_RED);

  // 自機（三角シップ）
  canvas.fillTriangle(playerX, 206, playerX - 12, 222, playerX + 12, 222, TFT_CYAN);
  canvas.fillRect(playerX - 3, 212, 6, 8, TFT_WHITE);

  canvas.pushSprite(0, 0);
  delay(22);
}
