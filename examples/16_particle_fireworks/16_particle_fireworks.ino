/**************************************************************************
 * 16_particle_fireworks for PicoBits（構造体 struct と配列の入門サンプル）
 *
 * ゲーム開発で「たくさんの敵やエフェクト」を扱うために必須となる
 * 構造体（struct）と配列の組み合わせを学びます。
 *
 * 操作:
 *   ・A ボタン      ：ランダムな位置にカラフルな花火を打ち上げ！
 *   ・B ボタン      ：3 連発スターマイン打ち上げ！
 *   ・十字キー      ：発射位置を微調整
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

// 1 粒の火花を表す構造体（位置・速度・色・寿命をひとまとめにする！）
struct Particle {
  float x, y;
  float vx, vy;
  uint16_t color;
  int life;
};

static constexpr int MAX_PARTICLES = 90;
Particle particles[MAX_PARTICLES];

const uint16_t FIRE_COLORS[] = {
  TFT_RED, TFT_YELLOW, TFT_CYAN, TFT_MAGENTA, TFT_GREEN, TFT_ORANGE, TFT_WHITE
};

LGFX_Sprite canvas(&tft);
int aimX = 120, aimY = 100;
unsigned long lastAutoMs = 0;

void spawnFirework(int cx, int cy) {
  uint16_t baseCol = FIRE_COLORS[random(7)];
  tone(PB_PIN_SPEAKER, 220 + random(240), 70);

  int spawned = 0;
  for (int i = 0; i < MAX_PARTICLES && spawned < 28; i++) {
    if (particles[i].life > 0) continue;
    float angle = (spawned * 6.28318f) / 28.0f + (random(-10, 10) * 0.02f);
    float spd   = 1.2f + (random(0, 26) * 0.12f);
    particles[i].x     = cx;
    particles[i].y     = cy;
    particles[i].vx    = cosf(angle) * spd;
    particles[i].vy    = sinf(angle) * spd - 0.6f;
    particles[i].color = (spawned % 4 == 0) ? TFT_WHITE : baseCol;
    particles[i].life  = 24 + random(18);
    spawned++;
  }
}

void setup() {
  pb.begin();
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  spawnFirework(120, 96);
}

void loop() {
  pb.update();

  if (pb.isPressed(PB_BTN_LEFT))  aimX = max(32, aimX - 4);
  if (pb.isPressed(PB_BTN_RIGHT)) aimX = min(208, aimX + 4);
  if (pb.isPressed(PB_BTN_UP))    aimY = max(36, aimY - 4);
  if (pb.isPressed(PB_BTN_DOWN))  aimY = min(170, aimY + 4);

  if (pb.wasPressed(PB_BTN_A)) {
    spawnFirework(aimX + random(-24, 25), aimY + random(-16, 17));
  }
  if (pb.wasPressed(PB_BTN_B)) {
    spawnFirework(60, 84);
    spawnFirework(120, 68);
    spawnFirework(180, 92);
  }
  // 2.2秒おきに自動で夜空に花火が咲く
  if (millis() - lastAutoMs > 2200) {
    lastAutoMs = millis();
    spawnFirework(40 + random(160), 46 + random(90));
  }

  // 夜空背景
  canvas.fillSprite(0x0008);
  // 照準マーカー（うっすら）
  canvas.drawCircle(aimX, aimY, 5, 0x3186);

  // 配列内のすべての火花をループで更新＆描画！
  int activeCount = 0;
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].life <= 0) continue;
    activeCount++;
    particles[i].x  += particles[i].vx;
    particles[i].y  += particles[i].vy;
    particles[i].vy += 0.09f; // 重力で下に落ちる
    particles[i].vx *= 0.98f; // 空気抵抗
    particles[i].life--;

    int r = (particles[i].life > 12) ? 2 : 1;
    canvas.fillCircle((int)particles[i].x, (int)particles[i].y, r, particles[i].color);
  }

  // 下部ガイド
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(TFT_LIGHTGREY, 0x0008);
  canvas.setCursor(8, 222);
  canvas.printf("A:花火  B:3連発  粒子:%02d", activeCount);

  canvas.pushSprite(0, 0);
  delay(25);
}
