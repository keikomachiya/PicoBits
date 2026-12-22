/**************************************************************************
このコードは、Raspberry Pi PicoでTFTディスプレイを使用して、
さまざまな図形やテキストを描画するプログラムです。
グラフィックを用いたアプリケーションを開発する際に役立つベースになるコードです。
 **************************************************************************/
#include <PicoBits.h>

float p = 3.1415926; // 円周率を定義

void setup() {


  //TFTディスプレイの初期設定
  tft.init();           // TFTディスプレイを初期化 (240x240)
  tft.setRotation(1);   // 画面を回転
  tft.setTextSize(4);   // 文字サイズを4倍に設定
  tft.setSwapBytes(true); // 色味補正を有効化 (無効にすると色がおかしくなる)
  digitalWrite(13, HIGH); // バックライトを点灯
}

void loop() {

  // テキストを表示
  tft.fillScreen(TFT_BLACK); // ↓テキストを白で表示
  testdrawtext("Lorem ipsum dolor sit amet, consectetur adipiscing elit. Curabitur adipiscing ante sed nibh tincidunt feugiat. Maecenas enim massa, fringilla sed malesuada et, malesuada sit amet turpis. Sed porttitor neque ut ante pretium vitae malesuada nunc bibendum. Nullam aliquet ultrices massa eu hendrerit. Ut sed nisi lorem. In vestibulum purus a tortor imperdiet posuere. ", TFT_WHITE);
  delay(1000); // 1秒待つ

  // tft.print関数のテスト
  tftPrintTest();
  delay(4000); // 4秒待つ

  // 1ピクセルを描画(ディスプレイ幅を２で割ったX座標,ディスプレイ高を２で割ったY座標,色)；
  tft.drawPixel(tft.width()/2, tft.height()/2, TFT_GREEN); // 画面中央に緑色のピクセルを描く
  delay(500); // 0.5秒待つ

  // 線を描くテスト
  testlines(TFT_YELLOW); // 黄色の線を描くテスト
  delay(500); // 0.5秒待つ

  // 最適化された線の描画テスト
  testfastlines(TFT_RED, TFT_BLUE); // 赤と青の線を描くテスト
  delay(500); // 0.5秒待つ

  // 矩形の描画テスト
  testdrawrects(TFT_GREEN); // 緑色の矩形を描くテスト
  delay(500); // 0.5秒待つ

  // 矩形を塗りつぶすテスト
  testfillrects(TFT_YELLOW, TFT_MAGENTA); // 黄色で塗りつぶし、マゼンタ色で枠を描く
  delay(500); // 0.5秒待つ

  // 画面を黒で塗りつぶし、円の描画テスト
  tft.fillScreen(TFT_BLACK);
  testfillcircles(10, TFT_BLUE); // 青い円を塗りつぶすテスト
  testdrawcircles(10, TFT_WHITE); // 白い円を描くテスト
  delay(500); // 0.5秒待つ

  // 角の丸い矩形の描画テスト
  testroundrects(); //下段のtestroundrects関数を呼び出し
  delay(500); // 0.5秒待つ

  // 三角形の描画テスト
  testtriangles(); //下段のtesttriangles関数を呼び出し
  delay(500); // 0.5秒待つ

  // メディアボタンの描画テスト
  mediabuttons(); //下段のmediabuttons関数を呼び出し
  delay(500); // 0.5秒待つ

  Serial.println("done"); // テスト完了メッセージをシリアルモニタに表示
  delay(1000); // 1秒待つ
}

// 線を描くテスト
void testlines(uint16_t color) {
  tft.fillScreen(TFT_BLACK);
  for (int16_t x=0; x < tft.width(); x+=6) {
    tft.drawLine(0, 0, x, tft.height()-1, color); // 左上から右下へ線を描く
    delay(0);
  }
  for (int16_t y=0; y < tft.height(); y+=6) {
    tft.drawLine(0, 0, tft.width()-1, y, color); // 左上から右へ線を描く
    delay(0);
  }

  tft.fillScreen(TFT_BLACK);
  for (int16_t x=0; x < tft.width(); x+=6) {
    tft.drawLine(tft.width()-1, 0, x, tft.height()-1, color); // 右上から左下へ線を描く
    delay(0);
  }
  for (int16_t y=0; y < tft.height(); y+=6) {
    tft.drawLine(tft.width()-1, 0, 0, y, color); // 右上から左下へ線を描く
    delay(0);
  }

  tft.fillScreen(TFT_BLACK);
  for (int16_t x=0; x < tft.width(); x+=6) {
    tft.drawLine(0, tft.height()-1, x, 0, color); // 左下から右上へ線を描く
    delay(0);
  }
  for (int16_t y=0; y < tft.height(); y+=6) {
    tft.drawLine(0, tft.height()-1, tft.width()-1, y, color); // 左下から右上へ線を描く
    delay(0);
  }

  tft.fillScreen(TFT_BLACK);
  for (int16_t x=0; x < tft.width(); x+=6) {
    tft.drawLine(tft.width()-1, tft.height()-1, x, 0, color); // 右下から左上へ線を描く
    delay(0);
  }
  for (int16_t y=0; y < tft.height(); y+=6) {
    tft.drawLine(tft.width()-1, tft.height()-1, 0, y, color); // 右下から左へ線を描く
    delay(0);
  }
}

// テキストを表示するテスト
void testdrawtext(char *text, uint16_t color) {
  tft.setCursor(0, 0); // カーソルの位置を設定
  tft.setTextColor(color); // テキストの色を設定
  tft.setTextWrap(true); // テキストの自動改行を有効にする
  tft.print(text); // テキストを表示
}

// tft.print関数のテスト
void tftPrintTest(void) {
  tft.setTextWrap(false); // テキストの自動改行を無効にする
  tft.fillScreen(TFT_BLACK);
  tft.setCursor(0, 30); // カーソルの位置を設定
  tft.setTextColor(TFT_RED); // テキストの色を設定
  tft.setTextSize(1); // 文字サイズを設定
  tft.println("Hello World!"); // テキストを表示
  tft.setTextColor(TFT_YELLOW); // テキストの色を設定
  tft.setTextSize(2); // 文字サイズを2倍に設定
  tft.println("Hello World!");
  tft.setTextColor(TFT_GREEN); // テキストの色を設定
  tft.setTextSize(3); // 文字サイズを3倍に設定
  tft.println("Hello World!");
  tft.setTextColor(TFT_BLUE); // テキストの色を設定
  tft.setTextSize(4); // 文字サイズを4倍に設定
  tft.print(1234.567); // 数値を表示
  delay(1500); // 1.5秒待つ

  tft.setCursor(0, 0); // カーソルの位置を設定
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE); // テキストの色を設定
  tft.setTextSize(0); // 文字サイズを設定
  tft.println("Hello World!"); // テキストを表示
  tft.setTextSize(1); // 文字サイズを1倍に設定
  tft.setTextColor(TFT_GREEN); // テキストの色を設定
  tft.print(p, 6); // 数値を表示
  tft.println(" Want pi?"); // テキストを表示
  tft.println(" ");
  tft.print(8675309, HEX); // 16進数で数値を表示
  tft.println(" Print HEX!");
  tft.println(" ");
  tft.setTextColor(TFT_WHITE); // テキストの色を設定
  tft.println("Sketch has been");
  tft.println("running for: ");
  tft.setTextColor(TFT_MAGENTA); // テキストの色を設定
  tft.print(millis() / 1000); // ミリ秒単位で経過時間を表示
  tft.setTextColor(TFT_WHITE); // テキストの色を設定
  tft.print(" seconds.");
}

// 最適化された線の描画テスト
void testfastlines(uint16_t color1, uint16_t color2) {
  tft.fillScreen(TFT_BLACK);
  for (int16_t y=0; y < tft.height(); y+=5) {
    tft.drawFastHLine(0, y, tft.width(), color1); // 横方向の線を描く
  }
  for (int16_t x=0; x < tft.width(); x+=5) {
    tft.drawFastVLine(x, 0, tft.height(), color2); // 縦方向の線を描く
  }
}

// 矩形の描画テスト
void testdrawrects(uint16_t color) {
  tft.fillScreen(TFT_BLACK);
  for (int16_t x=0; x < tft.width(); x+=6) {
    tft.drawRect(tft.width()/2 -x/2, tft.height()/2 -x/2, x, x, color); // 矩形を描く
  }
}

// 矩形を塗りつぶすテスト
void testfillrects(uint16_t color1, uint16_t color2) {
  tft.fillScreen(TFT_BLACK);
  for (int16_t x=tft.width()-1; x > 6; x-=6) {
    tft.fillRect(tft.width()/2 -x/2, tft.height()/2 -x/2, x, x, color1); // 矩形を塗りつぶす
    tft.drawRect(tft.width()/2 -x/2, tft.height()/2 -x/2, x, x, color2); // 枠を描く
  }
}

// 円を塗りつぶすテスト
void testfillcircles(uint8_t radius, uint16_t color) {
  for (int16_t x=radius; x < tft.width(); x+=radius*2) {
    for (int16_t y=radius; y < tft.height(); y+=radius*2) {
      tft.fillCircle(x, y, radius, color); // 円を塗りつぶす
    }
  }
}

// 円を描くテスト
void testdrawcircles(uint8_t radius, uint16_t color) {
  for (int16_t x=0; x < tft.width()+radius; x+=radius*2) {
    for (int16_t y=0; y < tft.height()+radius; y+=radius*2) {
      tft.drawCircle(x, y, radius, color); // 円を描く
    }
  }
}

// 角の丸い矩形の描画テスト
void testroundrects(void) {
  tft.fillScreen(TFT_BLACK);
  int color = 100;
  int i;
  for (i = 0; i < 24; i++) {
    int x0 = 0, y0 = 0;
    int w = tft.width() - 2*i;
    int h = tft.height() - 2*i;
    tft.drawRoundRect(x0, y0, w, h, 5, color); // 角の丸い矩形を描く
    color += 1100;
  }
}

// 三角形の描画テスト
void testtriangles(void) {
  tft.fillScreen(TFT_BLACK);
  int color = 0xF800;
  int t;
  int w = tft.width()/2;
  int x = tft.height()-1;
  int y = 0;
  int z = tft.width();
  for (t = 0 ; t <= 15; t+=1) {
    tft.drawTriangle(w, y, y, x, z, x, color); // 三角形を描く
    x-=4;
    y+=4;
    z-=4;
    color+=100;
  }
}

// メディアボタンの描画テスト（240x240 中央揃えに整形）
void mediabuttons(void) {
  uint16_t w = tft.width(), h = tft.height();
  tft.fillScreen(TFT_BLACK);

  const int btnW = 58, btnH = 58, gap = 12;
  const int startX = (w - (btnW * 3 + gap * 2)) / 2;
  const int y = (h - btnH) / 2;

  // 再生ボタン（赤三角）
  int x0 = startX;
  tft.fillRoundRect(x0, y, btnW, btnH, 10, TFT_WHITE);
  tft.fillTriangle(x0 + 20, y + 14, x0 + 20, y + 44, x0 + 44, y + 29, TFT_RED);

  // 一時停止ボタン（緑の2本線）
  int x1 = startX + btnW + gap;
  tft.fillRoundRect(x1, y, btnW, btnH, 10, TFT_WHITE);
  tft.fillRect(x1 + 16, y + 14, 10, 30, TFT_DARKGREEN);
  tft.fillRect(x1 + 32, y + 14, 10, 30, TFT_DARKGREEN);

  // 停止ボタン（青四角）
  int x2 = startX + (btnW + gap) * 2;
  tft.fillRoundRect(x2, y, btnW, btnH, 10, TFT_WHITE);
  tft.fillRect(x2 + 15, y + 15, 28, 28, TFT_BLUE);
}
