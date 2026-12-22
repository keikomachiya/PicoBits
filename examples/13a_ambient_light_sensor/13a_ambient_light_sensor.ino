/**************************************************************************
 * 13a_ambient_light_sensor for PicoBits（環境光センサの明るさ計測）
 *
 * 基板上の環境光センサ「ALS-PT19」（GP27 / ADC1）で周囲の明るさを測定し、
 * 生の ADC 値（0〜4095）と出力電圧（0.00〜3.30 V）を表示します。
 *
 * ※ ALS-PT19 は人間の目の視感度に近い可視光（約 390〜700 nm）を測定する
 *    環境光フォトトランジスタであり、専用の紫外線センサではありません。
 *    屋外・屋内や手で覆ったときの明るさ変化に応じて、ゲームの HP 回復や
 *    演出パラメータ（明暗・色味）を連動させてみましょう。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

int light;
#define LIGHT_PIN 27

void setup() {
  Serial.begin(115200);                   // シリアル通信速度を設定
  analogReadResolution(12);
  pinMode(LIGHT_PIN, INPUT);
  // TFTディスプレイの初期設定
  tft.init();                             // Init ST7789 240x240
  tft.fillScreen(TFT_BLACK);              // 背景の塗りつぶし
  tft.setRotation(1);                     // 画面回転
  tft.setTextSize(4);                     // サイズ
  tft.setSwapBytes(true);                 // 色味補正
  digitalWrite(13, HIGH);
}

void loop() {
  #define SAMPLE_TIME 100
  static unsigned int lastMillis = 0;
  if (millis() - lastMillis > SAMPLE_TIME) {
    light = analogRead(LIGHT_PIN);
    float volt = ((float)light * 3.3f) / 4096.0f; // 出力電圧 [V]（0.00〜3.30 V）
    Serial.print("Light:");
    Serial.print(light);
    Serial.print(" Volt:");
    Serial.println(volt, 2);

    // ディスプレイに表示
    tft.setTextSize(2);
    tft.setTextColor(TFT_DARKGREEN, TFT_BLACK);
    tft.setTextDatum(MC_DATUM); // 指定した座標中央に表示
    tft.drawString("Light: " + String(light) + "   ", tft.width() / 2, tft.height() / 2 - 18);
    tft.drawString("Volt: " + String(volt, 2) + " V  ", tft.width() / 2, tft.height() / 2 + 8);
    lastMillis = millis();
  }
}