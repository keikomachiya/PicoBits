/**************************************************************************
 * 06_pwm_sound_melody for PicoBits
 * 
 * 五音音階：D-F-G-A-Cで、はずむ3連符リズムを演奏します。
 * 液晶には黄緑の地に黒枠と手書き風の白黒縁文字「ピコビッツ」を表示し、
 * 音に合わせて軽快にバウンスします。（A/B ボタンでいつでも再再生できます）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include "MelodyBanner.h"

// 五音音階：A4, C5, D5, F5, G5, A5, C6, D6
const float sA4 = 440.000;
const float sC5 = 523.251;
const float sD5 = 587.330;
const float sF5 = 698.456;
const float sG5 = 783.991;
const float sA5 = 880.000;
const float sC6 = 1046.502;
const float sD6 = 1174.659;

const int mspb = 152; // 8分3連符のはずむリズム間隔（ミリ秒）

// 音階（D-F-G-A-C）によるマーチ
const float melody[] = {
  // フレーズ1
  sD5, sF5, 0, sD5, sF5, 0, sA5, sG5, 0, sF5, sD5, 0,
  sD5, sF5, 0, sG5, sA5, 0, sC6, sA5, 0, sG5, sF5, 0,
  // フレーズ2
  sD5, sF5, 0, sD5, sF5, 0, sA5, sG5, 0, sD5, sC5, 0,
  sA4, sC5, 0, sD5, sF5, 0, sG5, sD5, 0, 0, sD5, 0,
  // フレーズ3
  sG5, sF5, 0, sF5, sG5, sA5, sC6, sA5, sG5, sF5, 0,
  sD5, sC5, 0, sC5, sD5, sF5, sG5, sF5, sD5, sC5, 0, 0,
  // フィナーレ
  sD5, sF5, 0, sG5, sA5, 0, sC6, sD6, 0, sC6, sA5, 0,
  sG5, sA5, 0, sC6, 0, 0, sD6, 0, 0
};
const int melodyLength = sizeof(melody) / sizeof(melody[0]);

static constexpr uint16_t BG_LIME    = 0xAEEC; // RGB(168, 222, 56)
static constexpr uint16_t BG_LIME_LT = 0xBF4A; // RGB(189, 232, 87)

void drawPopScreen(int bounceY) {
  tft.fillScreen(BG_LIME);
  tft.fillRect(16, 16, 208, 208, BG_LIME_LT);
  tft.fillRect(24, 24, 192, 192, BG_LIME);
  int bx = (240 - PICOBITS_MELODY_BOX_W) / 2;
  int by = (240 - PICOBITS_MELODY_BOX_H) / 2 + bounceY;
  tft.pushImage(bx, by, PICOBITS_MELODY_BOX_W, PICOBITS_MELODY_BOX_H, PICOBITS_MELODY_BOX);
}

void playAinuMarch() {
  for (int i = 0; i < melodyLength; i++) {
    float f = melody[i];
    if (f == 0) {
      digitalWrite(LED_BUILTIN, LOW);
      noTone(PB_PIN_SPEAKER);
    } else {
      digitalWrite(LED_BUILTIN, HIGH);
      int bx = (240 - PICOBITS_MELODY_BOX_W) / 2;
      int by = (240 - PICOBITS_MELODY_BOX_H) / 2 + ((i % 2 == 0) ? -3 : 2);
      tft.fillRect(bx, by - 5, PICOBITS_MELODY_BOX_W, 5, BG_LIME);
      tft.fillRect(bx, by + PICOBITS_MELODY_BOX_H, PICOBITS_MELODY_BOX_W, 6, BG_LIME);
      tft.pushImage(bx, by, PICOBITS_MELODY_BOX_W, PICOBITS_MELODY_BOX_H, PICOBITS_MELODY_BOX);
      tone(PB_PIN_SPEAKER, (unsigned int)f);
    }
    delay(mspb);
  }
  digitalWrite(LED_BUILTIN, LOW);
  noTone(PB_PIN_SPEAKER);
  drawPopScreen(0);
}

void setup() {
  pb.begin();
  pinMode(LED_BUILTIN, OUTPUT);
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  drawPopScreen(0);
  playAinuMarch();
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_A) || pb.wasPressed(PB_BTN_B)) {
    playAinuMarch();
  }
  delay(20);
}
