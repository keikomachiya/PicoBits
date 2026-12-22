/* 
 * ＜温度を利用する＞
 * 1986年にハドソンが発売した『スターソルジャー』は縦スクロールのシューティングゲームで
 * 「パワーカプセル」を入手して、自機をパワーアップさせながらステージを攻略していきます。
 * コントローラーのマイクを利用する、ふたつの裏技がありました。
 * そのひとつは、ステージ3のふたつ目の大陸の「ある場所」を攻撃しながらマイクで叫ぶと、隠しアイテムが出現するというものです。
 * マイクはビートたけし作 たけしの挑戦状,バンゲリングベイ,ドラえもん,ゼルダの伝説などにも利用されました。
 * 拡張ポートにマイクもつけることもできますが、その他にセンサーの値を取得することで、
 * ゲームのパラメータやグラフィックなどに応答させることができます。

 * 酒を飲み続けながらアルコールセンサーに息を吹きかけないとゲームが続けられない仕組みを海外アーティストが作っていましたが、
 * リアルワールドとゲームを繋ぐ方法の一つとして、センサーの値を利用するとユニークなゲームが作れるかもしれません。

 * PicoBits基板は、温度センサIC「MCP9700」を実装することができます。
 * Microchip社の温度センサIC「MCP9700」は、-40℃から+125℃までの測定範囲で、
 * 0℃～+70℃の範囲では±4度（最大）の精度もつ温度をアナログ電圧に変換し出力します。
 * 電源とGND、VOUTをマイコンのADCにつなげばすぐに使うことができます。
 * 精度が欲しい場合は、少し高価である、精密級高精度温度センサーLM335Zに置き換え利用することも可能です。

 * Rasberry Pi Picoの12ビット4チャネルのA-Dコンバータ（0-3.3V 4095分解能）を持っています。
 * ADのAはアナログ、Dはデジタルの略で、ADコンバータはアナログ信号をデジタル信号に変換する機能です。
 * コンバータも略してADCと呼ばれることも多いです。
 * このADCは、GPIO26、GPIO27、GPIO28、GPIO29 とボードのコア温度を測るADC(4)の 5 つがあり、
 * このサンプルでは、温度センサをGPIOの26に接続された、温度センサICから外気温を計測し表示します。

 * 温度センサIC「MCP9700」の電源電圧は、2.3Vから5.5Vまで
 * PicoBitsの回路では、温度センサICへの給電を、Rasberry Pi Picoの3.3Vではなく、
 * アナログ入力用の基準電圧「ADC_VREF」から給電することで、
 * ADC（アナログ・デジタル変換）を使う場合に3V3の代わりに使い、
 * GNDはAGND（アナログ入力用の接地）に接続することで、精度の向上をはかっています。
 * 温度センサIC「MCP9700」のVOUTは、GPIO26につながっています。

 * センサーからの値は、次のような１次式で簡単に求められます。
 * 温度 = (センサ出力電圧 - 0℃の時のセンサ出力電圧) / 温度係数
 * MCP9700の温度係数は10mV/℃、また0℃の時のセンサ出力電圧は500mVとなっています。例えばセンサ出力電圧が750mVの時、
 * 温度 = (750mV - 500mV) / 10mV
 * 温度 = (250mV) / 10mV
 * 温度 = 25℃
 * となります。map関数でも電圧と動作温度にマップして温度を求めることもできます。

 * またRaspberry Pi Pico にはCPUの温度管理をするために温度センサーが内蔵されており、
 * この温度センサーは ADC に接続され、ADCの4番目の入力の値が温度センサー出力の電圧値となっています。
 * この値を計算する関数analogReadTemp()で、ボード内の温度を知ることができます。
 * それぞれの温度の値は、精度が低いので、実際の温度計の値などから計算式を微修正するか、
 * 絶対値ではなく電源を入れた際の値からどれくらい増減したか、相対的な値として利用するのも良いと思います。
 */

#include <PicoBits.h>

const int ADC0 = 26;

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(ADC0, INPUT);

  tft.init();                       // TFTを初期化
  tft.fillScreen(TFT_BLACK);        //背景の塗りつぶし
  tft.setRotation(1);               //画面回転
  tft.setTextSize(4);               //サイズ
  tft.setSwapBytes(true);           //falseの場合には色がおかしな状態で表示される
  digitalWrite(13, HIGH);           //TFTのバックライトを点灯
}

void loop() {
  // MCP9700の出力電圧を取得
  int reading = analogRead(ADC0);

  // センサ値を電圧mVに変換（3.3V > 3300mV）
  float voltage = ((long)reading * 3300) / 4095;
  // float voltage = map(reading, 0.0, 4095.0, 0, 3300);  //map関数を使った場合
  Serial.print(voltage);
  Serial.print(" mV, ");

  // 電圧mVから摂氏温度[C]に変換（10mV / 温度）
  float tempC = (voltage - 500) / 12.5; //実際は11.5-12.5mvくらい？
  // float tempC = (voltage - 500) / 10; //MCP9700は、0度で500mVのオフセットがのっているので500mVを引く
  // float tempC  = map(voltage, 100.0, 1750.0, -40.0, 125.0);  //map関数を使った場合
  Serial.print(tempC);
  Serial.print(" degress C, ");

  // Rasberry Pi Picoの内蔵温度センサーによるボードの温度を確認
  Serial.printf("Core temp: %2.1fC\n", analogReadTemp());

  // ディスプレイに表示
  tft.setTextSize(2);
  tft.setTextColor(TFT_DARKGREEN, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);//指定した座標中央に表示
  tft.drawString("Air  Temp:"+String(tempC,1)+"C", tft.width() / 2, tft.height() / 2 - 18); //温度センサの値
  tft.drawString("Core Temp:"+String(analogReadTemp(),1)+"C", tft.width() / 2, tft.height() / 2);  //Pico内蔵の温度センサの値
  //それぞれのセンサーの値の平均値を表示
  float average = (tempC + analogReadTemp())/2;
  tft.drawString("Avg  Temp:"+String(average,1)+"C", tft.width() / 2, tft.height() / 2 + 18);  //Pico内蔵の温度センサの値

  delay(1000);
}
