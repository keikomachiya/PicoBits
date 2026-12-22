/**************************************************************************
 * 02_bitmap_demo for PicoBits
 *
 * 白いキャンバス中央に公式 PicoBITS ロゴを配置し、黄色いベースラインの上を
 * マスコットがロゴの手前を横切って歩く（レイヤー合成）
 * 4 コマ歩行アニメーション・サンプルです。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <PicoBitsLogo.h>
#include <Picosso.h>

LGFX_Sprite canvas(&tft);

// 16x16 スプライトを透過色 (0x0000) を抜いて scale 倍で重ね描き（レイヤー合成！）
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

int walkX = -48;
int frameIdx = 0;

void setup() {
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  canvas.setSwapBytes(true); // RGB565配列のバイト順を正しく合わせてロゴをくっきり描画！
}

void loop() {
  const int scale   = 3; // 16x16 -> 48x48 px
  const int logoX   = (240 - PICOBITS_LOGO_W) / 2;
  const int logoY   = (240 - PICOBITS_LOGO_H) / 2;
  const int groundY = 196; // 黄色いラインをやや下にして、ピコッソの頭（ベレー帽）だけロゴ下端に少し重なる配置
  const int spriteY = groundY - PICOSSO_H * scale;

  // 1) 背景レイヤー：全面白＋中央に公式 PicoBITS ロゴ＋黄色いライン
  canvas.fillSprite(TFT_WHITE);
  canvas.pushImage(logoX, logoY, PICOBITS_LOGO_W, PICOBITS_LOGO_H, PICOBITS_LOGO);
  canvas.fillRect(0, groundY, 240, 3, 0xFEA0); // くっきり映える鮮やかな黄色ライン

  // 2) 手前レイヤー：ピコッソがロゴの手前を透過合成で歩いて横切る！
  drawSpriteTransparent(walkX, spriteY, PICOSSO_WALK[frameIdx], scale);

  canvas.pushSprite(0, 0);

  walkX += 8;
  if (walkX > 240) walkX = -PICOSSO_W * scale;
  frameIdx = (frameIdx + 1) % 4;

  delay(110);
}
