/**************************************************************************
 * 05_pwm_sound_basic for PicoBits
 *
 * PWM（パルス幅変調）のデューティ比（0〜255）を変えて音を出しつつ、
 * 同じデューティ比を「液晶の緑チャンネル（RGB の G 値）」と
 * 「Pico オンボード LED の明るさ」にも連動させて可視化する入門サンプルです。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

const int DUTIES[] = { 255, 192, 128, 64, 0 };
const int NUM_STEPS = sizeof(DUTIES) / sizeof(DUTIES[0]);

void showDutyVisual(int duty) {
  // デューティ比を RGB の G 値 (0..255) に変換して背景色にする
  uint16_t bgCol = tft.color565(0, duty, 24);
  tft.fillScreen(bgCol);

  uint16_t textCol = (duty > 140) ? TFT_BLACK : TFT_WHITE;
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(textCol, bgCol);
  tft.drawString("PWM デューティ比", 120, 56);

  tft.setFont(&fonts::Font6);
  tft.drawString(String(duty), 120, 120);

  // デューティ比のバーグラフ
  int barW = map(duty, 0, 255, 0, 180);
  tft.drawRect(30, 174, 180, 22, textCol);
  tft.fillRect(32, 176, barW > 4 ? barW - 4 : 0, 18, textCol);

  tft.setFont(&fonts::Font2);
  tft.drawString("RGB(0, " + String(duty) + ", 24)  LED PWM", 120, 214);
  tft.setTextDatum(TL_DATUM);
}

void setup() {
  pb.begin();
  pinMode(PB_PIN_SPEAKER, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  analogWriteFreq(440); // 440Hz (A4 ラの音) の PWM 周波数
  analogWriteRange(255);
}

void loop() {
  for (int i = 0; i < NUM_STEPS; i++) {
    int duty = DUTIES[i];
    analogWrite(PB_PIN_SPEAKER, duty); // スピーカー PWM 出力
    analogWrite(LED_BUILTIN, duty);    // Pico オンボード LED も PWM 調光
    showDutyVisual(duty);
    delay(700);
  }
}
