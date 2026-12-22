/**************************************************************************
 * 11_bounce_sequencer for PicoBits（ミニマル・マイクロサウンド・バウンスシーケンサー）
 *
 * 画面中央から十字キーで動かした照準ポイントまでベクトル線を引き、
 * A ボタンでボール（データ粒子）を発射するオーディオビジュアル・シーケンサーです。
 * 中心から照準までの距離に応じて初速が変化し、四方八方へ飛び出した粒子が
 * 4 面の壁に衝突すると、マイクロサウンド／デジタルノイズが鳴ります。
 *
 * 【拍子クオンタイズ＆4面サウンド設計】
 *   ・壁への衝突を 16 分音符グリッド（128 / 136 BPM）に自動整列し、
 *     複数のボールを放つだけでソリッドなミニマル・グリッチ音楽が生まれます。
 *   ・上壁 [SIN] ：高周波ピュアサイン波ピン（2k〜9.6kHz・位置で音程変化）
 *   ・下壁 [SUB] ：ディープ・サブサインキック（60Hz 付近＋クリックアタック）
 *   ・左壁 [NSE] ：デジタルノイズ・マイクロクリック ＆ 低音ローパスザーノイズ
 *   ・右壁 [DAT] ：サンプル＆ホールド・データストリーム・グリッチ音
 *
 * 操作:
 *   ・十字キー         ：中心からの発射照準（角度・距離＝速度）を移動
 *   ・A ボタン         ：中心から照準方向へボール発射（最大 12 個）
 *   ・B ボタン（短押し）：サウンドキット＆リズムモード切替（DATA.128 / LOW.128 / TEST.136 / FREE.PD）
 *   ・B ボタン（長押し）：画面内のボールを全消去（リセット）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <math.h>
#include "hardware/pwm.h"

// --- レイアウト定数（240x240 ソリッド・ミニマル設計）---
static constexpr int HEADER_H = 24;
static constexpr int ARENA_X0 = 0;    // 全画面アリーナ（ヘッダ直下〜画面最下部の 2px タイムライン直上）
static constexpr int ARENA_Y0 = 25;
static constexpr int ARENA_X1 = 239;
static constexpr int ARENA_Y1 = 237;
static constexpr int TIMELINE_Y = 238; // 最下部 2px タイムライン
static constexpr int CENTER_X = (ARENA_X0 + ARENA_X1) / 2; // 119
static constexpr int CENTER_Y = (ARENA_Y0 + ARENA_Y1) / 2; // 131

static constexpr int MAX_BALLS = 12;
static constexpr uint16_t PWM_WRAP = 2047; // 11-bit PWM (~122.1 kHz @ 250MHz)

// --- モノクロ＋レッド＋レモンイエロー配色（ソリッド・ミニマル設計）---
static constexpr uint16_t COL_BG      = 0x1082; // ダークグレー外枠
static constexpr uint16_t COL_HEADER  = 0xCE59; // ヘッダ帯ライトグレー
static constexpr uint16_t COL_BORDER  = 0x6B4D; // 枠線
static constexpr uint16_t COL_GRID    = 0x2945; // 補助軸
static constexpr uint16_t COL_DIMTEXT = 0x7BEF; // 微細ラベル
static constexpr uint16_t COL_LEMON   = 0xFFE6; // レモンイエロー（照準カーソル）

enum KitMode {
  KIT_DATA_128 = 0, // マイクロサウンド (128 BPM・左壁下で低音ザーも発音)
  KIT_LOW_128  = 1, // 低音ザーノイズ特化 (128 BPM・重厚なローパス・ザー音＋サブキック)
  KIT_TEST_136 = 2, // test pattern テストトーン＆極短クリック (136 BPM)
  KIT_FREE_PD  = 3  // リアルタイム物理発音（非クオンタイズ・ポリリズム）
};

struct Ball {
  bool  active;
  float x, y;
  float vx, vy;
  float prevX[3], prevY[3];
};

// --- Core 1: 4ch マイクロサウンド・シンセ（整数 LUT 高速・ゼロジッタ）---
int16_t SINE_LUT[256];

struct VoiceSub {
  volatile uint32_t remain;
  volatile uint32_t total;
  volatile uint32_t phaseAcc;
  volatile uint32_t baseStep; // Q24 phase increment
};
struct VoiceSine {
  volatile uint32_t remain;
  volatile uint32_t total;
  volatile uint32_t phaseAcc;
  volatile uint32_t phaseStep;
};
struct VoiceNoise {
  volatile uint32_t remain;
  volatile uint32_t total;
  volatile uint8_t  mode; // 0: crisp HP noise click, 1: ultra-short data tick, 2: low-pass dark rumble "ザーッ"
  volatile uint8_t  lpShift; // ローパス帯域調整 (2=880Hz, 3=440Hz)
};
struct VoiceData {
  volatile uint32_t remain;
  volatile uint32_t total;
  volatile uint16_t holdDiv;
  volatile uint16_t holdCnt;
  volatile int16_t  heldVal;
};

VoiceSub   vSub   = { 0, 1, 0, 0 };
VoiceSine  vSine  = { 0, 1, 0, 0 };
VoiceNoise vNoise = { 0, 1, 0, 3 };
VoiceData  vData  = { 0, 1, 8, 0, 0 };

// 状態変数
LGFX_Sprite canvas(&tft);
Ball balls[MAX_BALLS];
int  nextBallSlot = 0;

float aimX = CENTER_X + 46.0f;
float aimY = CENTER_Y - 32.0f;

KitMode kitMode = KIT_DATA_128;
int     curStep = 0; // 0..15 (16分音符ステップ)
unsigned long lastStepUs = 0;

// 壁ヒットの拍子クオンタイズ予約バッファ（0:TOP, 1:BOTTOM, 2:LEFT, 3:RIGHT）
bool  pendingWall[4] = { false, false, false, false };
float pendingPos[4]  = { 0.5f, 0.5f, 0.5f, 0.5f };

// 視覚フラッシュ演出（壁バーコード＆ヘッダ縦線）
uint8_t wallFlash[4]  = { 0, 0, 0, 0 };
uint8_t stepHit[16]   = { 0 };
uint8_t headerGlitch  = 0;
uint32_t visualSeed   = 0x13579BDFu;

// B ボタン長押し（全消去）判定
bool          bHolding = false;
unsigned long bDownMs  = 0;
bool          bCleared = false;

static inline uint32_t xorshift32(uint32_t& s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

static inline uint32_t hzToPhaseStep(float hz) {
  return (uint32_t)((hz * 4294967296.0) / 22050.0);
}

// --- Pure Data 風 4ch マイクロサウンド発音トリガ ---
void fireWallSound(int wall, float normPos) {
  wallFlash[wall] = 5;
  stepHit[curStep] = 6;
  headerGlitch = 4;

  bool tight = (kitMode == KIT_TEST_136);

  if (wall == 1) {
    // BOTTOM [SUB]: ディープ・サブサインキック (64-82Hz + クリックアタックで13mmスピーカーでも芯が出る)
    float f = tight ? 62.0f : (66.0f + normPos * 14.0f);
    vSub.baseStep = hzToPhaseStep(f);
    vSub.phaseAcc = 0;
    vSub.total    = tight ? 1550 : 2100; // ~70ms / ~95ms @ 22.05kHz
    vSub.remain   = vSub.total;
  } else if (wall == 0) {
    // TOP [SIN]: 高周波ピュアサイン・テストトーンピン (2k〜9.6kHz)
    static const float DATA_FREQS[6] = { 2000.0f, 3000.0f, 4000.0f, 6000.0f, 8000.0f, 9600.0f };
    static const float TEST_FREQS[6] = { 1000.0f, 2000.0f, 4000.0f, 8000.0f, 6000.0f, 10000.0f };
    int fi = min(5, max(0, (int)(normPos * 6.0f)));
    vSine.phaseStep = hzToPhaseStep(tight ? TEST_FREQS[fi] : DATA_FREQS[fi]);
    vSine.phaseAcc  = 0;
    vSine.total     = tight ? 420 : 620;
    vSine.remain    = vSine.total;
  } else if (wall == 2) {
    // LEFT [LOW / CLK]: 低音ノイズ（DATA.128 / LOW.128 / FREE.PD は左壁全面で発音）
    if (kitMode == KIT_TEST_136) {
      vNoise.mode   = 1; // 極短デジタルクリック
      vNoise.total  = 240;
      vNoise.remain = 240;
    } else if (kitMode == KIT_LOW_128) {
      // 重厚で長めの低音ノイズ (220ms..320ms)
      vNoise.mode    = 2;
      vNoise.lpShift = (normPos > 0.5f) ? 2 : 1; // 13mm スピーカーでしっかり響く低中域帯域
      vNoise.total   = 4800 + (uint32_t)(normPos * 2300.0f);
      vNoise.remain  = vNoise.total;
    } else {
      // DATA.128 / FREE.PD：左壁のどこに当たってもはっきり聞こえる低音ノイズ (140ms..220ms)
      vNoise.mode    = 2;
      vNoise.lpShift = (normPos > 0.5f) ? 2 : 1;
      vNoise.total   = 3100 + (uint32_t)(normPos * 1800.0f);
      vNoise.remain  = vNoise.total;
    }
  } else {
    // RIGHT [DAT]: Pure Data samphold~ デジタルクリック／データバースト
    vData.holdDiv = (uint16_t)(3 + (int)(normPos * 14.0f));
    vData.holdCnt = 0;
    vData.total   = tight ? 300 : 520;
    vData.remain  = vData.total;
  }
}

void clearAllBalls() {
  for (int i = 0; i < MAX_BALLS; i++) balls[i].active = false;
  for (int w = 0; w < 4; w++) pendingWall[w] = false;
  nextBallSlot = 0;
  // クリア確認の極短データクリック
  fireWallSound(2, 0.2f);
}

void launchBall() {
  float dx = aimX - (float)CENTER_X;
  float dy = aimY - (float)CENTER_Y;
  float dist = sqrtf(dx * dx + dy * dy);
  if (dist < 4.0f) {
    // 中心ちょうどにいる場合は右上方向へデフォルト発射
    dx = 20.0f; dy = -14.0f; dist = sqrtf(dx * dx + dy * dy);
  }
  // 中心からの距離 (4..105 px) に応じて速度を滑らかに決定 (0.8 .. 4.8 px/frame)
  float maxDist = 105.0f;
  float normDist = min(1.0f, dist / maxDist);
  float speed = 0.85f + normDist * 3.95f;

  // 空きスロット優先、満杯なら最も古いスロットを上書き
  int slot = -1;
  for (int i = 0; i < MAX_BALLS; i++) {
    if (!balls[i].active) { slot = i; break; }
  }
  if (slot < 0) {
    slot = nextBallSlot;
    nextBallSlot = (nextBallSlot + 1) % MAX_BALLS;
  }

  Ball& b = balls[slot];
  b.active = true;
  b.x = (float)CENTER_X;
  b.y = (float)CENTER_Y;
  b.vx = (dx / dist) * speed;
  b.vy = (dy / dist) * speed;
  for (int t = 0; t < 3; t++) { b.prevX[t] = b.x; b.prevY[t] = b.y; }

  // 発射瞬間の極小フィードバック・ティック
  vNoise.mode = 1;
  vNoise.total = 110;
  vNoise.remain = 110;
  headerGlitch = 2;
}

int countActiveBalls() {
  int c = 0;
  for (int i = 0; i < MAX_BALLS; i++) if (balls[i].active) c++;
  return c;
}

void updatePhysics() {
  const float minX = ARENA_X0 + 3.0f;
  const float maxX = ARENA_X1 - 3.0f;
  const float minY = ARENA_Y0 + 3.0f;
  const float maxY = ARENA_Y1 - 3.0f;

  for (int i = 0; i < MAX_BALLS; i++) {
    Ball& b = balls[i];
    if (!b.active) continue;

    b.prevX[2] = b.prevX[1]; b.prevY[2] = b.prevY[1];
    b.prevX[1] = b.prevX[0]; b.prevY[1] = b.prevY[0];
    b.prevX[0] = b.x;        b.prevY[0] = b.y;

    b.x += b.vx;
    b.y += b.vy;

    auto registerBounce = [&](int wall, float pos) {
      pos = max(0.0f, min(1.0f, pos));
      if (kitMode == KIT_FREE_PD) {
        fireWallSound(wall, pos);
      } else {
        // 拍子クオンタイズ：直後の 16 分音符タイミングで整列発音！
        pendingWall[wall] = true;
        pendingPos[wall]  = pos;
        if (wallFlash[wall] < 2) wallFlash[wall] = 2; // 物理衝突の瞬間にも微細反応
      }
    };

    if (b.x <= minX) {
      b.x = minX;
      b.vx = fabsf(b.vx);
      registerBounce(2, (b.y - minY) / (maxY - minY)); // LEFT [NSE]
    } else if (b.x >= maxX) {
      b.x = maxX;
      b.vx = -fabsf(b.vx);
      registerBounce(3, (b.y - minY) / (maxY - minY)); // RIGHT [DAT]
    }

    if (b.y <= minY) {
      b.y = minY;
      b.vy = fabsf(b.vy);
      registerBounce(0, (b.x - minX) / (maxX - minX)); // TOP [SIN]
    } else if (b.y >= maxY) {
      b.y = maxY;
      b.vy = -fabsf(b.vy);
      registerBounce(1, (b.x - minX) / (maxX - minX)); // BOTTOM [SUB]
    }
  }
}

void updateSequencerClock() {
  // 16分音符周期: 128 BPM = 117,187 us / 136 BPM = 110,294 us
  uint32_t stepUs = (kitMode == KIT_TEST_136) ? 110294UL : 117187UL;
  unsigned long nowUs = micros();
  if ((unsigned long)(nowUs - lastStepUs) >= stepUs) {
    lastStepUs += stepUs;
    if ((unsigned long)(nowUs - lastStepUs) > stepUs * 3UL) lastStepUs = nowUs;

    curStep = (curStep + 1) & 15;

    if (kitMode != KIT_FREE_PD) {
      for (int w = 0; w < 4; w++) {
        if (pendingWall[w]) {
          fireWallSound(w, pendingPos[w]);
          pendingWall[w] = false;
        }
      }
    }
  }
}

void drawUI() {
  canvas.fillSprite(COL_BG);

  // --- 上部ヘッダ帯（WAV プレイヤー風ライトグレー帯＋キネティック黒バーコード閃光）---
  canvas.fillRect(0, 0, 240, HEADER_H, COL_HEADER);
  canvas.drawFastHLine(0, HEADER_H, 240, COL_BORDER);

  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_BLACK, COL_HEADER);
  canvas.setCursor(8, 4);
  canvas.printf("BOUNCE.SEQ[%02d]", countActiveBalls());

  const char* modeLbl = (kitMode == KIT_DATA_128) ? "DATA.128"
                      : (kitMode == KIT_LOW_128)  ? "LOW.128"
                      : (kitMode == KIT_TEST_136) ? "TEST.136" : "FREE.PD";
  canvas.setTextColor((kitMode == KIT_FREE_PD) ? TFT_BLACK : TFT_RED, COL_HEADER);
  canvas.setCursor(166, 4);
  canvas.print(modeLbl);

  // 発音時にヘッダを鋭く横断する黒のバーコード閃光（test pattern 風）
  if (headerGlitch > 0) {
    for (int i = 0; i < 4; i++) {
      int bx = (int)(xorshift32(visualSeed) % 234);
      int bw = 1 + (int)(xorshift32(visualSeed) % 7);
      canvas.fillRect(bx, 0, bw, HEADER_H, TFT_BLACK);
    }
    headerGlitch--;
  }

  // --- メイン・アリーナ（純黒の幾何学空間）---
  canvas.fillRect(ARENA_X0, ARENA_Y0, ARENA_X1 - ARENA_X0 + 1, ARENA_Y1 - ARENA_Y0 + 1, TFT_BLACK);

  // 中心補助線（極薄点線）
  for (int x = ARENA_X0 + 6; x < ARENA_X1 - 4; x += 6) canvas.drawPixel(x, CENTER_Y, COL_GRID);
  for (int y = ARENA_Y0 + 6; y < ARENA_Y1 - 4; y += 6) canvas.drawPixel(CENTER_X, y, COL_GRID);
  // 中心オリジン十字
  canvas.drawFastHLine(CENTER_X - 4, CENTER_Y, 9, TFT_RED);
  canvas.drawFastVLine(CENTER_X, CENTER_Y - 4, 9, TFT_RED);

  // 壁ヒット時のソリッド・バーコードフラッシュ（壁全体が鋭く白発光）
  if (wallFlash[0] > 0) {
    int th = (wallFlash[0] >= 4) ? 5 : 2;
    canvas.fillRect(ARENA_X0, ARENA_Y0, ARENA_X1 - ARENA_X0 + 1, th, TFT_WHITE);
    wallFlash[0]--;
  }
  if (wallFlash[1] > 0) {
    int th = (wallFlash[1] >= 4) ? 5 : 2;
    canvas.fillRect(ARENA_X0, ARENA_Y1 - th + 1, ARENA_X1 - ARENA_X0 + 1, th, TFT_WHITE);
    wallFlash[1]--;
  }
  if (wallFlash[2] > 0) {
    int th = (wallFlash[2] >= 4) ? 5 : 2;
    canvas.fillRect(ARENA_X0, ARENA_Y0, th, ARENA_Y1 - ARENA_Y0 + 1, TFT_WHITE);
    wallFlash[2]--;
  }
  if (wallFlash[3] > 0) {
    int th = (wallFlash[3] >= 4) ? 5 : 2;
    canvas.fillRect(ARENA_X1 - th + 1, ARENA_Y0, th, ARENA_Y1 - ARENA_Y0 + 1, TFT_WHITE);
    wallFlash[3]--;
  }

  // 4面の壁ラベルバッジ（常時くっきり視認でき、衝突した瞬間は白地黒文字に反転発光！）
  auto drawWallBadge = [&](int x, int y, const char* txt, bool lit) {
    int w = 23, h = 11;
    uint16_t bg = lit ? TFT_WHITE : 0x18E3;
    uint16_t fg = lit ? TFT_BLACK : 0xC618;
    uint16_t bd = lit ? TFT_WHITE : 0x6B4D;
    canvas.fillRect(x, y, w, h, bg);
    canvas.drawRect(x, y, w, h, bd);
    canvas.setFont(&fonts::Font0);
    canvas.setTextColor(fg, bg);
    canvas.setCursor(x + 3, y + 2);
    canvas.print(txt);
  };
  const char* leftLbl = (kitMode == KIT_TEST_136) ? "CLK" : "LOW";
  drawWallBadge(CENTER_X - 11, ARENA_Y0 + 2,  "SIN",   wallFlash[0] > 0);
  drawWallBadge(CENTER_X - 11, ARENA_Y1 - 13, "SUB",   wallFlash[1] > 0);
  drawWallBadge(ARENA_X0 + 2,  CENTER_Y - 5,  leftLbl, wallFlash[2] > 0);
  drawWallBadge(ARENA_X1 - 25, CENTER_Y - 5,  "DAT",   wallFlash[3] > 0);

  // --- 中心 -> 照準ポイントのベクトル線＆フル幅クロスヘア＆速度表示 ---
  int ax = (int)aimX;
  int ay = (int)aimY;
  // カーソルを中心に壁面枠内いっぱいまで伸びる細い 1px 十字クロスヘア
  canvas.drawFastHLine(ARENA_X0, ay, ARENA_X1 - ARENA_X0 + 1, TFT_RED);
  canvas.drawFastVLine(ax, ARENA_Y0, ARENA_Y1 - ARENA_Y0 + 1, TFT_RED);
  // 中心からの発射ベクトル線
  canvas.drawLine(CENTER_X, CENTER_Y, ax, ay, TFT_WHITE);
  // 照準レティクル（ソリッドな赤四角枠＋中心点）
  canvas.drawRect(ax - 3, ay - 3, 7, 7, TFT_RED);
  canvas.drawPixel(ax, ay, TFT_WHITE);

  // 距離から算出した速度数値を照準横に極小表示
  float dx = aimX - (float)CENTER_X;
  float dy = aimY - (float)CENTER_Y;
  int vPct = min(100, (int)(sqrtf(dx * dx + dy * dy) * 100.0f / 105.0f));
  int tx = (ax > 184) ? (ax - 34) : (ax + 6);
  int ty = (ay < ARENA_Y0 + 12) ? (ay + 6) : (ay - 10);
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(0xAD55, TFT_BLACK);
  canvas.setCursor(tx, ty);
  canvas.printf("V:%03d", vPct);

  // --- 発射されたデータ粒子（ボール）と微細軌跡 ---
  for (int i = 0; i < MAX_BALLS; i++) {
    const Ball& b = balls[i];
    if (!b.active) continue;
    canvas.drawPixel((int)b.prevX[2], (int)b.prevY[2], 0x3186);
    canvas.fillRect((int)b.prevX[1] - 1, (int)b.prevY[1] - 1, 2, 2, 0x528A);
    canvas.fillRect((int)b.prevX[0] - 1, (int)b.prevY[0] - 1, 3, 3, 0x9492);
    // 本体：ソリッドな 5x5 白スクエア
    canvas.fillRect((int)b.x - 2, (int)b.y - 2, 5, 5, TFT_WHITE);
  }

  // --- 最下部 2px 16 ステップ・タイムライン（現在拍＝レモンイエロー）---
  const int barY = TIMELINE_Y;
  const int barH = 2;
  canvas.fillRect(0, barY, 240, barH, TFT_BLACK);
  for (int s = 0; s < 16; s++) {
    int sx = s * 15;
    bool isBeat = ((s & 3) == 0);
    uint16_t col = 0x2104;
    if (s == curStep && kitMode != KIT_FREE_PD) {
      col = COL_LEMON;
    } else if (stepHit[s] > 0) {
      col = (stepHit[s] >= 4) ? TFT_WHITE : 0x9492;
    } else if (isBeat) {
      col = 0x4208;
    }
    canvas.fillRect(sx, barY, 14, barH, col);
    if (stepHit[s] > 0) stepHit[s]--;
  }

  // --- 操作ガイド（英数字のみ・アリーナ左下に極小表示）---
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(0x4A49, TFT_BLACK);
  canvas.setCursor(4, ARENA_Y1 - 9);
  canvas.print("A:FIRE B:MODE");

  canvas.pushSprite(0, 0);
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  for (int i = 0; i < MAX_BALLS; i++) balls[i].active = false;
  lastStepUs = micros();
}

void loop() {
  pb.update();

  // A ボタン：中心から照準方向へ発射！
  if (pb.wasPressed(PB_BTN_A)) {
    launchBall();
  }

  // B ボタン：短押しでキット切替、0.55秒長押しで全ボール消去
  if (pb.wasPressed(PB_BTN_B)) {
    bHolding = true;
    bCleared = false;
    bDownMs  = millis();
  }
  if (bHolding && pb.isPressed(PB_BTN_B)) {
    if (!bCleared && (millis() - bDownMs >= 550)) {
      clearAllBalls();
      bCleared = true;
    }
  }
  if (bHolding && !pb.isPressed(PB_BTN_B)) {
    if (!bCleared) {
      kitMode = (KitMode)(((int)kitMode + 1) % 4);
      headerGlitch = 4;
      // 切替確認音（LOW.128 選択時は低音ノイズを試聴）
      if (kitMode == KIT_LOW_128) fireWallSound(2, 0.75f);
      else fireWallSound(0, 0.5f);
    }
    bHolding = false;
  }

  updateSequencerClock();

  static unsigned long lastFrameMs = 0;
  if (millis() - lastFrameMs >= 16) { // ~60 FPS スムーズ操作＆描画
    lastFrameMs = millis();

    // 十字キーで照準を滑らかに移動（60Hz 基準で一定速度・斜め入力対応）
    const float aimSpeed = 2.4f;
    if (pb.isPressed(PB_BTN_LEFT))  aimX -= aimSpeed;
    if (pb.isPressed(PB_BTN_RIGHT)) aimX += aimSpeed;
    if (pb.isPressed(PB_BTN_UP))    aimY -= aimSpeed;
    if (pb.isPressed(PB_BTN_DOWN))  aimY += aimSpeed;
    aimX = max((float)(ARENA_X0 + 6), min((float)(ARENA_X1 - 6), aimX));
    aimY = max((float)(ARENA_Y0 + 6), min((float)(ARENA_Y1 - 6), aimY));

    updatePhysics();
    drawUI();
  }
}

// --- Core 1: 22.05kHz 4ch Pure Data マイクロサウンド DSP（高速整数 LUT）＋ 11-bit ΔΣ PWM ---
void setup1() {
  for (int i = 0; i < 256; i++) {
    SINE_LUT[i] = (int16_t)(sinf((6.2831853f * i) / 256.0f) * 32767.0f);
  }
  gpio_set_function(PB_PIN_SPEAKER, GPIO_FUNC_PWM);
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  gpio_set_slew_rate(PB_PIN_SPEAKER, GPIO_SLEW_RATE_FAST);
  uint slice = pwm_gpio_to_slice_num(PB_PIN_SPEAKER);
  pwm_config cfg = pwm_get_default_config();
  pwm_config_set_clkdiv(&cfg, 1.0f);
  pwm_config_set_wrap(&cfg, PWM_WRAP);
  pwm_init(slice, &cfg, true);
  pwm_set_gpio_level(PB_PIN_SPEAKER, PWM_WRAP / 2);
}

void loop1() {
  static uint64_t nextUsQ16 = 0;
  static int32_t  errAcc    = 0;
  static uint32_t lfsr      = 0xACE1u;
  static int32_t  prevNoise = 0;
  static int32_t  lpNoise1  = 0;
  static int32_t  lpNoise2  = 0;

  uint64_t nowQ16 = time_us_64() << 16;
  if (nextUsQ16 == 0) nextUsQ16 = nowQ16;
  if ((int64_t)(nowQ16 - nextUsQ16) < 0) return;
  nextUsQ16 += (45ULL << 16) + 23035ULL; // 22.05 kHz
  if ((int64_t)(nowQ16 - nextUsQ16) > (5000ULL << 16)) {
    nextUsQ16 = nowQ16 + (45ULL << 16);
  }

  int32_t mix = 0;

  // 1) SUB-SINE KICK (osc~ pitch drop + single-sample DC click + 13mm speaker presence)
  uint32_t rem = vSub.remain;
  if (rem > 0) {
    uint32_t tot = vSub.total ? vSub.total : 1;
    uint32_t el  = tot - rem;
    uint32_t lin = (rem << 8) / tot; // 0..256
    uint32_t env = (lin * lin) >> 8; // 0..256
    uint32_t step = vSub.baseStep;
    if (el < 280) step += ((280 - el) * 65000UL); // 13ms のパンチあるピッチドロップ
    uint32_t ph = vSub.phaseAcc + step;
    vSub.phaseAcc = ph;
    // 基音＋わずかな2倍音で小型スピーカーでも「ドッ」と太く聴こえる
    int32_t fundamental = (int32_t)SINE_LUT[ph >> 24];
    int32_t harmonic    = (int32_t)SINE_LUT[(ph >> 23) & 0xFF] >> 2;
    int32_t s = ((fundamental + harmonic) * (int32_t)env) >> 9;
    if (el < 4) s += 16000;
    mix += s;
    vSub.remain = rem - 1;
  }

  // 2) HIGH-FREQ PURE SINE PIN (osc~ test-tone needle)
  rem = vSine.remain;
  if (rem > 0) {
    uint32_t tot = vSine.total ? vSine.total : 1;
    uint32_t el  = tot - rem;
    uint32_t env = 256;
    if (el < 12) env = (el << 8) / 12;
    else if (rem < 32) env = (rem << 8) / 32;
    uint32_t ph = vSine.phaseAcc + vSine.phaseStep;
    vSine.phaseAcc = ph;
    mix += (((int32_t)SINE_LUT[ph >> 24] * (int32_t)env) >> 10);
    vSine.remain = rem - 1;
  }

  // 3) PURE DATA NOISE (mode 0/1: 高域クリック, mode 2: 低音ザーノイズ lop~)
  rem = vNoise.remain;
  if (rem > 0) {
    uint32_t tot = vNoise.total ? vNoise.total : 1;
    uint32_t el  = tot - rem;
    lfsr = (lfsr >> 1) ^ (-(int32_t)(lfsr & 1u) & 0xB400u);
    int32_t n = (int32_t)(lfsr & 0xFFFFu) - 32768;

    if (vNoise.mode == 2) {
      // 低音「ザァーーッ」ノイズ（13mm スピーカーでもしっかり迫力が出る中低域ローパス＋サステイン設計）
      uint8_t sh = vNoise.lpShift; // 1 (~1.8kHz ダークノイズ) / 2 (~900Hz 重低音ザー)
      lpNoise1 += (n - lpNoise1) >> 1;
      lpNoise2 += (lpNoise1 - lpNoise2) >> sh;
      uint32_t env;
      uint32_t halfTot = tot >> 1;
      if (el < 48) {
        env = (el << 8) / 48;            // 2ms 立ち上がり
      } else if (el < halfTot) {
        env = 256;                        // 前半 50% は音圧を維持して持続感を確保
      } else {
        env = (rem << 8) / (tot - halfTot); // 後半なめらかに減衰
      }
      // しっかり音圧を引き上げて存在感ある低音ザーに（3.0x＋飽和クランプ）
      int32_t body = lpNoise2 * 3;
      if (body > 29000) body = 29000;
      else if (body < -29000) body = -29000;
      mix += (body * (int32_t)env) >> 8;
    } else {
      uint32_t lin = (rem << 8) / tot;
      uint32_t env = (vNoise.mode == 1) ? (((lin * lin) >> 8) * lin >> 8) : ((lin * lin) >> 8);
      int32_t hp = (n - prevNoise) >> 1;
      prevNoise = n;
      mix += (hp * (int32_t)env) >> 9;
    }
    vNoise.remain = rem - 1;
  }

  // 4) SAMPLE-AND-HOLD DATA GLITCH (noise~ -> samphold~)
  rem = vData.remain;
  if (rem > 0) {
    uint32_t tot = vData.total ? vData.total : 1;
    uint32_t lin = (rem << 8) / tot;
    uint32_t env = (lin * lin) >> 8;
    if (vData.holdCnt == 0) {
      lfsr = (lfsr >> 1) ^ (-(int32_t)(lfsr & 1u) & 0xB400u);
      vData.heldVal = (int16_t)((lfsr & 0xFFFFu) - 32768);
      vData.holdCnt = vData.holdDiv;
    } else {
      vData.holdCnt--;
    }
    mix += ((int32_t)vData.heldVal * (int32_t)env) >> 9;
    vData.remain = rem - 1;
  }

  // 飽和クランプ＋1次ΔΣノイズシェーピングで 11-bit PWM 出力
  if (mix > 32767) mix = 32767;
  else if (mix < -32768) mix = -32768;
  int32_t u16 = mix + 32768;
  int32_t shaped = u16 + errAcc;
  int32_t q = shaped >> 5;
  if (q < 0) q = 0;
  else if (q > PWM_WRAP) q = PWM_WRAP;
  errAcc = shaped - (q << 5);
  pwm_set_gpio_level(PB_PIN_SPEAKER, (uint16_t)q);
}
