/**************************************************************************
 * 04_move_and_draw for PicoBits（変数・座標・条件分岐の入門サンプル）
 *
 * アンプラグド教材『P-Jump』で学んだ「変数」「座標(x, y)」「if文（条件分岐）」を
 * 実機で体験するための最初のインタラクティブ・プログラムです。
 *
 * 操作:
 *   ・十字キー      ：ピコッソ（絵筆カーソル）を動かしてキャンバスに絵を描く
 *   ・A ボタン      ：絵の具の色を切り替え（5色パレット）
 *   ・B ボタン      ：壁で跳ね返るペイントボールを ON/OFF（速度と反転の体験）
 *   ・中央 (CTRL)   ：キャンバスを白紙にリセット
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <Picosso.h>

// --- プレイヤー（絵筆）の座標変数 ---
int x = 120;
int y = 130;
int speed = 3;

// --- 絵の具カラーパレット ---
const uint16_t PALETTE[] = { TFT_RED, TFT_BLUE, TFT_GREEN, TFT_ORANGE, TFT_MAGENTA };
const char* COLOR_NAMES[] = { "あか", "あお", "みどり", "オレンジ", "むらさき" };
int colorIdx = 0;

// --- 壁で跳ね返るボールの変数 ---
bool ballActive = false;
int bx = 60, by = 90;
int vx = 3,  vy = 2;

void drawHeader() {
  tft.fillRect(0, 0, 240, 28, 0x1082);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_WHITE, 0x1082);
  tft.setCursor(6, 8);
  tft.print("A:いろ  B:ボール  C:けす");
  tft.fillCircle(224, 14, 8, PALETTE[colorIdx]);
  tft.drawCircle(224, 14, 8, TFT_WHITE);
}

void clearCanvas() {
  tft.fillRect(0, 28, 240, 212, TFT_WHITE);
  drawHeader();
}

void setup() {
  pb.begin();
  clearCanvas();
}

void loop() {
  pb.update();

  // 1) Aボタンで色変更、Bボタンで跳ね返りボール切替、中央で全消去
  if (pb.wasPressed(PB_BTN_A)) {
    colorIdx = (colorIdx + 1) % 5;
    tone(PB_PIN_SPEAKER, 523 + colorIdx * 80, 40);
    drawHeader();
  }
  if (pb.wasPressed(PB_BTN_B)) {
    ballActive = !ballActive;
    tone(PB_PIN_SPEAKER, ballActive ? 880 : 330, 60);
  }
  if (pb.wasPressed(PB_BTN_CENTER)) {
    tone(PB_PIN_SPEAKER, 260, 80);
    clearCanvas();
  }

  // 2) 十字キーで座標 (x, y) を更新（画面外に出ないよう if 文で制限）
  bool moved = false;
  if (pb.isPressed(PB_BTN_LEFT))  { x -= speed; moved = true; }
  if (pb.isPressed(PB_BTN_RIGHT)) { x += speed; moved = true; }
  if (pb.isPressed(PB_BTN_UP))    { y -= speed; moved = true; }
  if (pb.isPressed(PB_BTN_DOWN))  { y += speed; moved = true; }

  if (x < 6)   x = 6;
  if (x > 233) x = 233;
  if (y < 34)  y = 34;
  if (y > 233) y = 233;

  // 動いたら絵の具の点を描く
  if (moved) {
    tft.fillCircle(x, y, 4, PALETTE[colorIdx]);
  }

  // 3) 跳ね返りボールの移動と壁判定（if 文で速度の符号を反転！）
  if (ballActive) {
    tft.fillCircle(bx, by, 5, TFT_WHITE); // 軌跡を残したい場合はこの行を消す！
    bx += vx;
    by += vy;
    if (bx <= 8 || bx >= 232) {
      vx = -vx;
      tone(PB_PIN_SPEAKER, 660, 20);
    }
    if (by <= 36 || by >= 232) {
      vy = -vy;
      tone(PB_PIN_SPEAKER, 440, 20);
    }
    tft.fillCircle(bx, by, 5, PALETTE[colorIdx]);
    tft.drawCircle(bx, by, 5, TFT_BLACK);
  }

  delay(16); // 約 60 fps
}
