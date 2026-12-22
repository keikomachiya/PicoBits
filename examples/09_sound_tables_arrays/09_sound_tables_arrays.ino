/**************************************************************************
 * 09_sound_tables_arrays for PicoBits
 *
 * Mozzi の 11 種類のバンブー（竹）波形テーブルを 3 ボイスでポリフォニック演奏し、
 * 鳴った音の大きさ・音色に合わせて Core 0 側で液晶に大小の円をリアルタイム描画します。
 * （Core 1 で Mozzi 音声処理を行うため、液晶を描画しても音が途切れません！）
 *
 * Original Mozzi example: Tim Barrass 2012 (CC BY-NC-SA)
 * Adapted for PicoBits dual-core audiovisual demo: Kei KOMACHIYA 2026
 **************************************************************************/
#include <PicoBits.h>
#include <MozziGuts.h>
#include <Sample.h>
#include <EventDelay.h>
#include <mozzi_rand.h>
#include "samples/bamboo/bamboo_00_2048_int8.h"
#include "samples/bamboo/bamboo_01_2048_int8.h"
#include "samples/bamboo/bamboo_02_2048_int8.h"
#include "samples/bamboo/bamboo_03_2048_int8.h"
#include "samples/bamboo/bamboo_04_2048_int8.h"
#include "samples/bamboo/bamboo_05_2048_int8.h"
#include "samples/bamboo/bamboo_06_2048_int8.h"
#include "samples/bamboo/bamboo_07_2048_int8.h"
#include "samples/bamboo/bamboo_08_2048_int8.h"
#include "samples/bamboo/bamboo_09_2048_int8.h"
#include "samples/bamboo/bamboo_10_2048_int8.h"

EventDelay kTriggerDelay;
EventDelay kTriggerSlowDelay;

byte ms_per_note = 120;
const byte NUM_PLAYERS = 3;
const byte NUM_TABLES  = 11;

Sample<BAMBOO_00_2048_NUM_CELLS, AUDIO_RATE> aSample[NUM_PLAYERS] = {
  Sample<BAMBOO_00_2048_NUM_CELLS, AUDIO_RATE>(BAMBOO_00_2048_DATA),
  Sample<BAMBOO_01_2048_NUM_CELLS, AUDIO_RATE>(BAMBOO_01_2048_DATA),
  Sample<BAMBOO_02_2048_NUM_CELLS, AUDIO_RATE>(BAMBOO_02_2048_DATA),
};

const int8_t* tables[NUM_TABLES] = {
  BAMBOO_00_2048_DATA, BAMBOO_01_2048_DATA, BAMBOO_02_2048_DATA,
  BAMBOO_03_2048_DATA, BAMBOO_04_2048_DATA, BAMBOO_05_2048_DATA,
  BAMBOO_06_2048_DATA, BAMBOO_07_2048_DATA, BAMBOO_08_2048_DATA,
  BAMBOO_09_2048_DATA, BAMBOO_10_2048_DATA
};

byte gain[NUM_PLAYERS];

// Core 1 (音) -> Core 0 (絵) へトリガーイベントを渡す共有変数
volatile uint32_t noteSeq   = 0;
volatile uint8_t  lastTable = 0;
volatile uint8_t  lastGain  = 128;

// 各バンブー波形テーブル (00..10) の実測ピッチ順位（0=最低音 〜 10=最高音）
// 高い音ほど画面の上側、低い音ほど画面の下側に円が現れる！
const uint8_t PITCH_RANK[NUM_TABLES] = { 9, 10, 0, 1, 3, 4, 5, 6, 2, 7, 8 };

// 11 音色に対応する竹・自然カラーパレット（低音＝深い青緑 → 高音＝明るい黄白）
const uint16_t RING_COLORS[NUM_TABLES] = {
  0x24BE, 0x05DF, 0x07E8, 0x27F0, 0x57EA, 0x87E0,
  0xBFE0, 0xFFE0, 0xFE60, 0xFD20, 0xFFFF
};

struct CircleVis {
  int16_t x, y;
  int16_t r, maxR;
  uint16_t col;
  bool active;
};
static constexpr int MAX_CIRCLES = 12;
CircleVis circles[MAX_CIRCLES];
LGFX_Sprite canvas(&tft);

void setup() {
  pb.begin();
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
  canvas.fillSprite(0x0842);
  canvas.pushSprite(0, 0);
}

void loop() {
  static uint32_t seenSeq = 0;
  static int nextSlot = 0;

  // Core 1 で新しいバンブー音が鳴ったら円を生成！
  uint32_t curSeq = noteSeq;
  if (curSeq != seenSeq) {
    seenSeq = curSeq;
    uint8_t tbl  = lastTable % NUM_TABLES;
    uint8_t rank = PITCH_RANK[tbl]; // 0(低音) .. 10(高音)
    uint8_t g    = lastGain;

    CircleVis& c = circles[nextSlot];
    c.x      = 28 + (int16_t)(random(184));
    // 音程の高低を Y 座標へ連動（高音=上 y≈38、低音=下 y≈206）
    c.y      = (int16_t)map(rank, 0, NUM_TABLES - 1, 206, 38) + (int16_t)random(-5, 6);
    c.r      = 4;
    c.maxR   = 10 + (int16_t)map(g, 80, 255, 8, 44); // 音量に比例した大きさの円！
    c.col    = RING_COLORS[rank];
    c.active = true;
    nextSlot = (nextSlot + 1) % MAX_CIRCLES;
  }

  // オフスクリーン描画で滑らかに波紋を広げる
  canvas.fillSprite(0x0842);
  // 音程の高低が直感的に分かる淡い五線風ガイドライン
  for (int l = 0; l < 5; l++) {
    canvas.drawFastHLine(10, 44 + l * 40, 220, 0x10C4);
  }
  for (int i = 0; i < MAX_CIRCLES; i++) {
    if (!circles[i].active) continue;
    int r = circles[i].r;
    canvas.drawCircle(circles[i].x, circles[i].y, r, circles[i].col);
    if (r > 3) canvas.drawCircle(circles[i].x, circles[i].y, r - 2, circles[i].col);
    if (r < 12) canvas.fillCircle(circles[i].x, circles[i].y, max(1, 10 - r), circles[i].col);
    circles[i].r += 2;
    if (circles[i].r >= circles[i].maxR) circles[i].active = false;
  }

  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(TFT_LIGHTGREY, 0x0842);
  canvas.setCursor(8, 6);
  canvas.printf("Bamboo  Pitch:%2d  Vol:%3d", PITCH_RANK[lastTable % NUM_TABLES] + 1, lastGain);
  canvas.pushSprite(0, 0);
  delay(25);
}

// --- Core 1: Mozzi 音声処理専用 ---
void setup1() {
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  for (int i = 0; i < NUM_PLAYERS; i++) {
    aSample[i].setFreq((float)BAMBOO_00_2048_SAMPLERATE / (float)BAMBOO_00_2048_NUM_CELLS);
  }
  kTriggerDelay.set(ms_per_note);
  kTriggerSlowDelay.set(ms_per_note * 6);
  startMozzi();
}

void loop1() {
  audioHook();
}

void triggerNote(byte& player) {
  byte g = rand((byte)80, (byte)255);
  byte t = rand(NUM_TABLES);
  gain[player] = g;
  aSample[player].setTable(tables[t]);
  aSample[player].start();
  lastTable = t;
  lastGain  = g;
  noteSeq++;
  player = (player + 1) % NUM_PLAYERS;
}

void updateControl() {
  static byte player = 0;
  if (kTriggerDelay.ready()) {
    triggerNote(player);
    kTriggerDelay.start();
  }
  if (kTriggerSlowDelay.ready()) {
    triggerNote(player);
    kTriggerSlowDelay.start();
  }
}

AudioOutput_t updateAudio() {
  long asig = 0;
  for (byte i = 0; i < NUM_PLAYERS; i++) {
    asig += (int)aSample[i].next() * gain[i];
  }
  return MonoOutput::fromAlmostNBit(14, asig).clip();
}
