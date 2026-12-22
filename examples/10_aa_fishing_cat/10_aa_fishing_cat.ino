/**************************************************************************
 * 10_aa_fishing_cat for PicoBits（純テキスト AA 釣りネコ＆Mozzi 4和音ピアノ）
 *
 * 図形描画を一切使わず、100% 文字（アスキーアート／顔文字）だけで動きを描きます。
 * Core 0 で船・釣り糸「|」・餌「。」・波「～」・2匹の魚をオフスクリーン文字描画し、
 * Core 1 で Mozzi の 4 和音ピアノサンプルを並行再生します。
 *
 * 操作:
 *   ・十字キー 左 / 右 ：釣りネコのボートを左右に動かす
 *   ・十字キー 上 / 下 ：文字の釣り糸「|」と餌「。」を上げ下げする
 *   ・A / B / 中央(C)  ：Mozzi ピアノ和音を演奏（魚が餌の近くなら釣れる！）
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <MozziGuts.h>
#include <Sample.h>
#include "tables/first.h"
#include "tables/second.h"
#include "tables/third.h"
#include "tables/fourth.h"

Sample<FIRST_DATA_NUM_CELLS,  AUDIO_RATE> piano1(FIRST_DATA_DATA);
Sample<SECOND_DATA_NUM_CELLS, AUDIO_RATE> piano2(SECOND_DATA_DATA);
Sample<THIRD_DATA_NUM_CELLS,  AUDIO_RATE> piano3(THIRD_DATA_DATA);
Sample<FOURTH_DATA_NUM_CELLS, AUDIO_RATE> piano4(FOURTH_DATA_DATA);

LGFX_Sprite canvas(&tft);

float boatX    = 40.0f;
float lineStep = 1.0f;  // 0.0 .. 5.0（文字の行数で釣り糸を伸縮）
float waveT    = 0.0f;

float fish1X   = 148.0f; // ('-' ミэ )Э  左へ泳ぐ魚
float fish2X   = 28.0f;  // ε( //・3・)  右へ泳ぐ魚

unsigned long happyUntilMs = 0;
int catchCount = 0;
volatile uint8_t pendingChord = 0;

void setup() {
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
}

void loop() {
  pb.update();

  waveT += 0.07f;
  if (waveT > 6.28318f) waveT -= 6.28318f;
  int bobY = (int)(sinf(waveT) * 2.0f);

  // ボート左右移動
  if (pb.isPressed(PB_BTN_LEFT))  boatX = max(4.0f,  boatX - 2.4f);
  if (pb.isPressed(PB_BTN_RIGHT)) boatX = min(96.0f, boatX + 2.4f);

  // 釣り糸（文字行数）の上下
  if (pb.isPressed(PB_BTN_DOWN))  lineStep = min(4.8f, lineStep + 0.12f);
  if (pb.isPressed(PB_BTN_UP))    lineStep = max(0.0f, lineStep - 0.12f);

  // 海の中の 2 匹の AA 魚が泳ぐ
  fish1X -= 0.9f;
  if (fish1X < -104.0f) fish1X = 244.0f;
  fish2X += 0.7f;
  if (fish2X > 244.0f) fish2X = -104.0f;

  // 竿から真っ直ぐ垂れる糸の正確な X 座標（bx + 112）と餌の Y 座標
  int bx = (int)boatX;
  int by = 24 + bobY;
  int lineX = bx + 112;
  int lineRows = (int)lineStep;
  int baitY = by + 106 + lineRows * 16;

  // 和音ボタン入力（Aで引き上げ＆魚ヒット判定）
  if (pb.wasPressed(PB_BTN_A)) {
    bool hit1 = (abs(lineX - ((int)fish1X + 40)) < 38 && abs(baitY - 166) < 22);
    bool hit2 = (abs(lineX - ((int)fish2X + 44)) < 38 && abs(baitY - 194) < 22);
    if (hit1 || hit2) {
      catchCount++;
      happyUntilMs = millis() + 1100;
      pendingChord = 4;
      lineStep = 0.0f;
      if (hit1) fish1X = 244.0f;
      if (hit2) fish2X = -104.0f;
    } else {
      pendingChord = 1;
    }
  }
  if (pb.wasPressed(PB_BTN_B))      pendingChord = 2;
  if (pb.wasPressed(PB_BTN_CENTER)) pendingChord = 3;

  bool happy = (millis() < happyUntilMs);

  // 100% 純白キャンバス＋文字だけで描く世界
  const uint16_t BG  = TFT_WHITE;
  const uint16_t INK = 0x18E3;
  canvas.fillSprite(BG);

  canvas.setFont(&fonts::lgfxJapanGothic_16);
  canvas.setTextColor(INK); // 透過文字描画（重なりも自然！）

  // 左上の月／太陽「。」
  canvas.drawString("。", 18, 16 + (int)(cosf(waveT) * 2.0f));

  // --- 竿の先端「/」と垂直の糸「|」が x = bx + 112 でピッタリ一直線に揃う AA ---
  // lgfxJapanGothic_16 は半角 8px・全角 16px 幅
  canvas.drawString("/|",             bx + 104, by);       // | = bx + 112
  canvas.drawString("^,,^",           bx + 40,  by + 18);
  canvas.drawString("/ |",            bx + 96,  by + 18);  // | = bx + 112
  canvas.drawString(happy ? "(^・ω・)" : "(´・ω・)", bx + 16, by + 36);
  canvas.drawString("/  |",           bx + 88,  by + 36);  // | = bx + 112
  canvas.drawString("___(",           bx + 0,   by + 54);
  canvas.drawString("つ┬つ",          bx + 40,  by + 54);
  canvas.drawString("__|",            bx + 96,  by + 54);  // | = bx + 112
  canvas.drawString("_",              bx + 120, by + 54);
  canvas.drawString("\\------------|/", bx + 8, by + 72);  // | = bx + 112
  canvas.drawString("\\___________/|",  bx + 16, by + 90); // | = bx + 112

  // 揺れる波「～」（水面＋海中）
  int wOff = (int)(sinf(waveT) * 6.0f);
  canvas.setTextColor(0x5AEB);
  canvas.drawString("～   ～   ～   ～   ～", -8 + wOff, 128);
  canvas.drawString(" ～   ～   ～   ～   ～", -4 - wOff, 156);
  canvas.drawString("～   ～   ～   ～   ～", -10 + wOff, 184);

  // --- 水中の釣り糸「|」と餌「o」（竿の「|」と一直線に揃えて描画） ---
  canvas.setTextColor(INK);
  for (int r = 0; r < lineRows; r++) {
    canvas.drawString("|", lineX, by + 108 + r * 16);
  }
  if (lineRows > 0) {
    // 糸の先端の文字の餌（赤い「・」または「o」）
    canvas.setTextColor(0xC800);
    canvas.drawString("o", lineX, by + 108 + lineRows * 16);
  }

  // 泳ぐ 2 匹の AA 魚
  canvas.setTextColor(INK);
  canvas.drawString("('-' ミэ )Э", (int)fish1X, 158 + (int)(sinf(waveT + 1.0f) * 3.0f));
  canvas.drawString("ε( //・3・)",  (int)fish2X, 186 + (int)(cosf(waveT) * 3.0f));

  // 釣れたときの文字演出
  if (happy) {
    canvas.setFont(&fonts::lgfxJapanGothic_12);
    canvas.setTextColor(0xC800);
    canvas.drawString("つれた!", bx + 16, by + 4);
  }

  // 右上スコア＆下部ガイド（すべて文字のみ）
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(0x6B4D);
  canvas.setCursor(172, 6);
  canvas.printf("FISH:%d", catchCount);
  canvas.setCursor(8, 224);
  canvas.print("左右:船 上下:糸 A/B/C:和音＆釣る");

  canvas.pushSprite(0, 0);
  delay(25);
}

// --- Core 1: Mozzi ピアノ和音再生 ---
void setup1() {
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  piano1.setFreq((float)FIRST_DATA_SAMPLERATE  / (float)FIRST_DATA_NUM_CELLS);
  piano2.setFreq((float)SECOND_DATA_SAMPLERATE / (float)SECOND_DATA_NUM_CELLS);
  piano3.setFreq((float)THIRD_DATA_SAMPLERATE  / (float)THIRD_DATA_NUM_CELLS);
  piano4.setFreq((float)FOURTH_DATA_SAMPLERATE / (float)FOURTH_DATA_NUM_CELLS);
  startMozzi();
}

void loop1() {
  audioHook();
}

void updateControl() {
  uint8_t c = pendingChord;
  if (c != 0) {
    pendingChord = 0;
    if (c == 1) piano1.start();
    if (c == 2) piano2.start();
    if (c == 3) piano3.start();
    if (c == 4) { piano1.start(); piano4.start(); }
  }
}

AudioOutput_t updateAudio() {
  int sig = ((int)piano1.next() + (int)piano2.next() + (int)piano3.next() + (int)piano4.next()) * 3;
  return MonoOutput::fromAlmostNBit(10, sig).clip();
}
