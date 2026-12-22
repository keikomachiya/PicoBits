/*
 * 06_pwm_sound_phase for PicoBits
 *
 * Raspberry Pi Pico のデュアルコア（Core 0: loop(), Core 1: loop1()）を活用し、
 * 同じ12音モチーフをわずかな時間差（20 ms）で並行再生することでリズムと響きが
 * 徐々に変化していく「フェーズ・シフティング（位相ずらし）」を体験するサンプルです。
 * （ミニマル・ミュージックにおける位相ずらしの音楽的手法を応用しています）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 */
#include <PicoBits.h>

const int buzzerPin = PB_PIN_SPEAKER;

// 12音ペンタトニック・フェーズモチーフ（C5, D5, G5, A5, E5...）
const int melody[] = {
  523, 587, 784, 880, 659, 587,
  523, 880, 784, 659, 587, 784
};
const int numNotes = sizeof(melody) / sizeof(melody[0]);
const int noteDuration = 120; // 各音の長さ（ms）

void setup() {
  pb.begin();
  pinMode(buzzerPin, OUTPUT);
  tft.fillScreen(TFT_BLACK);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(16, 96);
  tft.println("Dual-Core Phase Sound");
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(16, 124);
  tft.println("Core 0 + Core 1 並列演奏");
}

void loop() {
  for (int i = 0; i < numNotes; i++) {
    tone(buzzerPin, melody[i], noteDuration);
    delay(noteDuration + 20);
  }
}

void setup1() {
}

void loop1() {
  for (int i = 0; i < numNotes; i++) {
    tone(buzzerPin, melody[i], noteDuration);
    delay(noteDuration + 20);
  }
  delay(20); // 1サイクルごとに20msずつ位相をずらす
}
