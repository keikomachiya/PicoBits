/**************************************************************************
 * 03_time_and_serial for PicoBits
 *
 * delay() を使わず millis() で経過時間を管理しながら、白い画面中央の公式ロゴの手前を
 * マスコットが歩きつつ、シリアルモニタ（115200 bps）へ経過時間を出力します。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <PicoBitsLogo.h>
#include <Picosso.h>

LGFX_Sprite canvas(&tft);

unsigned long lastAnimMs = 0;
unsigned long lastLogMs  = 0;
const unsigned long ANIM_INTERVAL_MS = 140;
const unsigned long LOG_INTERVAL_MS  = 1000;

int frameIdx = 0;
int walkX = -48;
unsigned long elapsedSec = 0;

void drawSpriteTransparent(int x, int y, const uint16_t* data, int scale) {
  for (int row = 0; row < PICOSSO_H; row++) {
    for (int col = 0; col < PICOSSO_W; col++) {
      uint16_t c = pgm_read_word(&data[row * PICOSSO_W + col]);
      if (c != 0x0000) {
        canvas.fillRect(x + col * scale, y + row * scale, scale, scale, c);
      }
    }
  }
}

void renderFrame() {
  const int scale   = 3;
  const int logoX   = (240 - PICOBITS_LOGO_W) / 2;
  const int logoY   = (240 - PICOBITS_LOGO_H) / 2;
  const int groundY = 196;
  const int spriteY = groundY - PICOSSO_H * scale;

  canvas.fillSprite(TFT_WHITE);
  canvas.pushImage(logoX, logoY, PICOBITS_LOGO_W, PICOBITS_LOGO_H, PICOBITS_LOGO);
  canvas.fillRect(0, groundY, 240, 3, 0xFEA0);
  drawSpriteTransparent(walkX, spriteY, PICOSSO_WALK[frameIdx], scale);

  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(MC_DATUM);
  canvas.setTextColor(0x5AEB, TFT_WHITE);
  canvas.drawString("TIME: " + String(elapsedSec) + " s (Serial 115200)", 120, 220);
  canvas.setTextDatum(TL_DATUM);

  canvas.pushSprite(0, 0);
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  canvas.setSwapBytes(true);
  renderFrame();
}

void loop() {
  unsigned long now = millis();

  if (now - lastAnimMs >= ANIM_INTERVAL_MS) {
    lastAnimMs = now;
    walkX += 7;
    if (walkX > 240) walkX = -PICOSSO_W * 3;
    frameIdx = (frameIdx + 1) % 4;
    renderFrame();
  }

  if (now - lastLogMs >= LOG_INTERVAL_MS) {
    lastLogMs = now;
    elapsedSec = now / 1000UL;
    Serial.printf("[Time] %lu sec | frame=%d | x=%d\n", elapsedSec, frameIdx, walkX);
    renderFrame();
  }
}
