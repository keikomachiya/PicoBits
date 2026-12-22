 /* ＜環境光を利用する＞
 * 2003年に発売されたゲームボーイアドバンス用のゲーム「ボクらの太陽」は、
 * ゲームカートリッジに"UVセンサー"が組み込まれていて、主人公が太陽のちからを借り、
 * 敵を倒すというコンセプトで、日光のない夜間や屋内では満足に遊ぶことができないゲームソフトでした。
 * このサンプルコードは、環境光センサーで読み取った明るさを測定し、ディスプレイに表示させます。
 * センサーの値を取得することで、明るさに応じ、“Hit Point”を回復させたり、
 * ゲームのパラメータやグラフィックなどに応答させることができます。
 * 明るさセンサー「ALS-PT19」は、赤外線を含まない人間の目のスペクトルに近い明るさの値を取得することができ、
 * 紫外線（UV）のA波長とB波長のスペクトルをカバーしているとのことで、
 * あくまで目安ですが、出力電圧を0.1Vで割ることでUVインデックスに変換することができるとのこと。
 * 電圧値[v] は、読み取り値 * 電源電圧の3.3v / Picoの分解能4096で求められるので、それに0.1vを割ることで求められるそうです。
 * 単純に暗いところや明るいところに移動しないといけないゲームとか考えても面白いかもしれません。
 * UVインデックスとは
 * 11+	 極端に強い	日中の外出は出来るだけ控えよう。必ず、長袖シャツ、日焼け止めクリーム、帽子を利用しよう。
 * 10	   非常に強い
 * ７〜９	強い	日中は出来るだけ日陰を利用しよう。出来るだけ、長袖シャツ、日焼け止めクリーム、帽子を利用しよう。
 * ３〜６ 中程度
 * １〜２	弱い	安心して外で過ごせます。
 */
#include <PicoBits.h>

int light;
#define LIGHT_PIN 27

void setup() {
  Serial.begin(115200);                   //シリアルの通信速度を設定
  analogReadResolution(12);
  pinMode(LIGHT_PIN, INPUT);
  // TFTディスプレイの初期設定
  tft.init();                             // Init ST7789 240x240
  tft.fillScreen(TFT_BLACK);              //背景の塗りつぶし
  tft.setRotation(1);                     //画面回転
  tft.setTextSize(4);                     //サイズ
  tft.setSwapBytes(true);                 //色味補正
  digitalWrite(13, HIGH);
}

void loop() {
  #define SAMPLE_TIME 100
  static unsigned int lastMillis = 0;
  if ( millis() - lastMillis > SAMPLE_TIME ) {
      light = analogRead(LIGHT_PIN);
      Serial.println(light);
      // ディスプレイに表示
      tft.setTextSize(2);
      tft.setTextColor(TFT_DARKGREEN, TFT_BLACK);
      tft.setTextDatum(MC_DATUM);//指定した座標中央に表示
      tft.drawString("Light:"+String(light), tft.width() / 2, tft.height() / 2 - 18); //環境光センサの値
      float UV = ((long)light * 3.3) / 4096 / 0.1;   //電圧値[v] は、読み取り値 * 電源3.3v(3300mv) / 分解能4096 で求められるので、UV値は、電圧値[v] から　0.1vを割り求めている。
      tft.drawString("UV Index:"+String(UV), tft.width() / 2, tft.height() / 2 ); //電圧変換したUVインデックスの値
      lastMillis = millis();
  }
}