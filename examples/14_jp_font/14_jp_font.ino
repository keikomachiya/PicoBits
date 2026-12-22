/**************************************************************************
 * 14_jp_font for PicoBits（日本語フォント基礎 ＋ 青空文庫ミニ読書）
 *
 * LovyanGFX に内蔵された日本語フォント（lgfxJapanGothic）を外部ライブラリ不要で
 * そのまま表示するシンプルなサンプルです。
 * A ボタンを押すと、中谷宇吉郎『雪』（青空文庫・パブリックドメイン）の名文を
 * 電子書籍のようにページ送りして読むことができます。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

// 中谷宇吉郎『雪』（1938年・青空文庫パブリックドメインより抜粋）
const char* PAGES[] = {
  "　雪は天から送られた\n手紙である。\n\n　結晶の形を見れば、\n上空の気象状態が\n分かるのである。",
  "　天然の雪の結晶は、\n一つとしてまったく\n同じ形のものはない。\n\n　六角形の対称のなかに\n無限の変化が宿る。",
  "　自然の造形の美しさは\n物理法則と偶然とが\n織りなす芸術である。\n\n  ― 中谷宇吉郎『雪』"
};
const int NUM_PAGES = sizeof(PAGES) / sizeof(PAGES[0]);
int pageIdx = -1; // -1: 最初のシンプル表示画面

void drawIntroScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(true, true);

  tft.setFont(&fonts::lgfxJapanGothic_24);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(16, 36);
  tft.println("こんにちは！");

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(16, 86);
  tft.println("PicoBits の日本語表示は");
  tft.setCursor(16, 112);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.println("そのまま使えます！");

  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setCursor(16, 178);
  tft.println("> Push A : 青空文庫ミニ読書");
}

void drawBookPage(int idx) {
  // 紙のような生成り背景（Kindle / 文庫本風）
  const uint16_t PAPER = 0xF7BE;
  const uint16_t INK   = 0x18E3;
  tft.fillScreen(PAPER);
  tft.drawRect(8, 8, 224, 224, 0x9CD3);

  // 1行ごとに左余白 x=20・行間 26px で美しく揃えて描画
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(INK, PAPER);
  int y = 24;
  String line = "";
  for (const char* p = PAGES[idx]; ; p++) {
    if (*p == '\n' || *p == '\0') {
      tft.setCursor(20, y);
      tft.print(line);
      line = "";
      y += 24;
      if (*p == '\0') break;
    } else {
      line += *p;
    }
  }

  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(0x5AEB, PAPER);
  tft.setCursor(20, 208);
  tft.printf("%d / %d   A:次へ  B:もどる", idx + 1, NUM_PAGES);
}

void setup() {
  pb.begin();
  drawIntroScreen();
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_A)) {
    tone(PB_PIN_SPEAKER, 660, 25);
    pageIdx = (pageIdx + 1) % NUM_PAGES;
    drawBookPage(pageIdx);
  }
  if (pb.wasPressed(PB_BTN_B)) {
    tone(PB_PIN_SPEAKER, 440, 25);
    pageIdx = -1;
    drawIntroScreen();
  }
  delay(20);
}
