/**************************************************************************
このコードは、ライブラリMozziを利用したサウンドシーケンサーです。
シーケンサー、主に音楽データの自動演奏機能を持つ機器を示します。

カーソルを動かしてそれぞれ音が割り当てられた８トラックに音のタイミングを記述しながら、
音楽を演奏することができます。
カスタマイズすれば、音ゲーなどにも活用することができるかもしれません。

電子音楽家のFendoapさんの「ESP32とmozziで作る電子楽器_メモ_備忘録1 & 2」、
Akihiko Taniguchiさんの「電子楽器をつくる#1　ESP32とMozzi編」を参考にしています。
**************************************************************************/
#include <PicoBits.h>

#include <MozziGuts.h>
#include <Sample.h>  // Sample template
//  #define MOZZI_AUDIO_PIN_1 4  // GPIO pin number, can be any pin

//switch
#define swA 14 //Aボタン  GP15  
#define swB 15 //Bボタン  GP17  
#define CTRL 3 //ジョイスティック中央  GP3 
#define UP 4 //ジョイスティック上  GP2 
#define DOWN 7 //ジョイスティック下  GP18  
#define LEFT 6 //ジョイスティック左  GP16  
#define RIGHT 5 //ジョイスティック右 GP20 

int btnU;
int btnD;
int btnL;
int btnR;
int btnA;
int btnB;
int btnC;

boolean seq_drum[8][16] = {
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },  
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },  
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } 
};

String seq_drum_kick = "----------------";
String seq_drum_snare3 = "----------------";
String seq_drum_snare4 = "----------------";
String seq_drum_hihat1 = "----------------";
String seq_drum_hihat2 = "----------------";
String seq_drum_clap1 = "----------------";
String seq_drum_water1 = "----------------";
String seq_drum_snap1 = "----------------";

#include "tables/snd00.h"
#include "tables/snd01.h"
#include "tables/snd02.h"
#include "tables/snd03.h"
#include "tables/snd04.h"
#include "tables/snd05.h"
#include "tables/snd06.h"
#include "tables/snd07.h"

Sample<snd00_NUM_CELLS, AUDIO_RATE> snd00(snd00_DATA);
Sample<snd01_NUM_CELLS, AUDIO_RATE> snd01(snd01_DATA);
Sample<snd02_NUM_CELLS, AUDIO_RATE> snd02(snd02_DATA);
Sample<snd03_NUM_CELLS, AUDIO_RATE> snd03(snd03_DATA);
Sample<snd04_NUM_CELLS, AUDIO_RATE> snd04(snd04_DATA);
Sample<snd05_NUM_CELLS, AUDIO_RATE> snd05(snd05_DATA);
Sample<snd06_NUM_CELLS, AUDIO_RATE> snd06(snd06_DATA);
Sample<snd07_NUM_CELLS, AUDIO_RATE> snd07(snd07_DATA);

int cursor_x_drum = 0;
int cursor_y_drum = 0;
int cursor_select = 0;

int master_count = 0;


void setup(void) {

  pinMode(swA, INPUT_PULLUP);
  pinMode(swB, INPUT_PULLUP);
  pinMode(CTRL, INPUT_PULLUP);
  pinMode(UP, INPUT_PULLUP);
  pinMode(DOWN, INPUT_PULLUP);
  pinMode(LEFT, INPUT_PULLUP);
  pinMode(RIGHT, INPUT_PULLUP);

  tft.init();           // Init ST7789 240x240
  tft.setSwapBytes(true);
  tft.fillScreen(TFT_BLACK);               //背景の塗りつぶし
  tft.setRotation(1);                      //画面回転
  tft.setTextSize(2);                      //テキストサイズ
  digitalWrite(13, HIGH);
  set_freq();
}


void loop() {
  btnC = digitalRead(CTRL);
  btnU = digitalRead(UP);
  btnD = digitalRead(DOWN);
  btnL = digitalRead(LEFT);
  btnR = digitalRead(RIGHT);
  btnA = digitalRead(swA);
  btnB = digitalRead(swB);

  if (btnA) {
  }
  if (btnB) {
  }
  // if (btnX) {
  // }
  // if (btnY) {
  // }
  drum_seq_disp();
}


void setup1() {
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
  startMozzi();
}
void loop1() {
  audioHook();
}

unsigned long prev = 0;
unsigned long next;
unsigned long interval = 120;

void updateControl() {
  unsigned long curr = millis();
  if ((curr - prev) >= interval) {  
    drum_part();
    master_count += 1;
    if (master_count == 16) {
      master_count = 0;
    }             
    prev = curr;
  }
}


float gain = 280; // 音量をしっかり聞き取りやすく強化
AudioOutput_t updateAudio() {
  int32_t mix = ((int32_t)snd00.next() + (int32_t)snd01.next() + (int32_t)snd02.next() + (int32_t)snd03.next() +
                 (int32_t)snd04.next() + (int32_t)snd05.next() + (int32_t)snd06.next() + (int32_t)snd07.next()) * (int32_t)gain;
  if (mix > 32767) mix = 32767;
  if (mix < -32768) mix = -32768;
  return MonoOutput::from16Bit((int16_t)mix);
}

void drum_part() {
  if (seq_drum[0][master_count]) {
    snd00.start();
  }
  if (seq_drum[1][master_count]) {
    snd01.start();
  }
  if (seq_drum[2][master_count]) {
    snd02.start();
  }
  if (seq_drum[3][master_count]) {
    snd03.start();
  }
  if (seq_drum[4][master_count]) {
    snd04.start();
  }
  if (seq_drum[5][master_count]) {
    snd05.start();
  }
  if (seq_drum[6][master_count]) {
    snd06.start();
  }
  if (seq_drum[7][master_count]) {
    snd07.start();
  }
}
void drum_seq_disp() {

  //u8g2.clearBuffer();
  //tft.fillRect(0,0,180,180,TFT_BLACK);
  //tft.fillScreen(TFT_BLACK);
  set_drum_seq();

  //u8g2.setFont(u8g2_font_artossans8_8r);

  // u8g2.drawHLine(master_count * 8, 0, 8);
  //tft.drawFastHLine(master_count * 12, 0, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 7, 8);
  //tft.drawFastHLine(master_count * 12, 15, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 15, 8);
  tft.drawFastHLine(master_count * 12+20, 61, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 23, 8);
  tft.drawFastHLine(master_count * 12+20, 77, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 31, 8);
  tft.drawFastHLine(master_count * 12+20, 93, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 39, 8);
  tft.drawFastHLine(master_count * 12+20, 109, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 47, 8);
  tft.drawFastHLine(master_count * 12+20, 125, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 55, 8);
  tft.drawFastHLine(master_count * 12+20, 141, 8,TFT_WHITE);
  //u8g2.drawHLine(master_count * 8, 63, 8);
  tft.drawFastHLine(master_count * 12+20, 157, 8,TFT_WHITE);


  tft.fillRect(cursor_x_drum * 12+20, cursor_y_drum * 16+46, 12, 16,TFT_WHITE);
  tft.setCursor(20, 46);
  tft.print(seq_drum_kick);
  // tft.drawChar(0, 8,"seq_drum_kick",TFT_WHITE,TFT_BLACK,2);
  tft.setCursor(20, 62);
  tft.print(seq_drum_snare3);
  // tft.drawChar(0, 16,"seq_drum_snare3",TFT_WHITE,TFT_BLACK,2);
  tft.setCursor(20, 78);
  tft.print(seq_drum_snare4);
    // tft.drawChar(0, 24,"seq_drum_snare4",TFT_WHITE,TFT_BLACK,2);
  tft.setCursor(20, 94);
  tft.print(seq_drum_hihat1);
  // tft.drawChar(0, 32,"seq_drum_hihat1",TFT_WHITE,,TFT_BLACK,2);
  tft.setCursor(20, 110);
  tft.print(seq_drum_hihat2);
  // tft.drawChar(0, 40,"seq_drum_hihat2",TFT_WHITE,,TFT_BLACK,2);
  tft.setCursor(20, 126);
  tft.print(seq_drum_clap1);
  // tft.drawChar(0, 48,"seq_drum_clap1",TFT_WHITE,,TFT_BLACK,2);
  tft.setCursor(20, 142);
  tft.print(seq_drum_water1);
  // tft.drawChar(0, 56,"seq_drum_water1",TFT_WHITE,,TFT_BLACK,2);
  tft.setCursor(20, 158);
  tft.print(seq_drum_snap1);
  // tft.drawChar(0, 64,"seq_drum_snap1",TFT_WHITE,,TFT_BLACK,2);
  tft.setCursor(20, 190);
  tft.print("gain:");
  tft.setCursor(80, 190);
  tft.print((int)gain);
  tft.setCursor(130, 190);
  tft.print("BPM:");
  tft.setCursor(178, 190);
  tft.print((int)interval);
  
}

int f_cursor_x_drum;
int f_cursor_y_drum;
int cursor_x;
int cursor_y;

void set_drum_seq() {

    if (btnL==0 && btnB==0) {
      cursor_x = -1;
    }else if (btnR==0 && btnB==0) {
      cursor_x = 1;
    }else if (btnL==0) {
      cursor_x = -1;
    }else if (btnR==0) {
      cursor_x = 1;
    }else{
      cursor_x = 0;
    }
    //interval
    if (btnD==0 && btnA==0) {
      gain--;
    }else if (btnU==0 && btnA==0) {
      gain++;
    }else if (btnD==0 && btnB==0) {
      interval--;
    }else if (btnU==0 && btnB==0) {
      interval++;
    }else if (btnD==0) {
      cursor_y = 1;
    }else if (btnU==0) {
      cursor_y = -1;
    }else{
      cursor_y = 0;
    }
   delay(130); // カーソルが1マスずつ狙いやすいリピート間隔に調整
  // f_cursor_x_drum += cursor_x;
  // f_cursor_y_drum += cursor_y;
  
  // cursor_x_drum = f_cursor_x_drum;
  // cursor_y_drum = f_cursor_y_drum;

  cursor_x_drum += cursor_x;
  cursor_y_drum += cursor_y;

  if (cursor_x_drum < 0) {
    f_cursor_x_drum = 0;
    cursor_x_drum = 0;
  }
  if (cursor_x_drum > 15) {
    f_cursor_x_drum = 15;

    cursor_x_drum = 15;
  }
  if (cursor_y_drum < 0) cursor_y_drum = 0;
  if (cursor_y_drum > 7) cursor_y_drum = 7;

  if (!btnA) {
    // tft.setCursor(0, 180);
    // tft.print("btnA");
    seq_drum[cursor_y_drum][cursor_x_drum] = true;
  }
  if (!btnB) {
    // tft.setCursor(0, 186);
    // tft.print("btnB");
    seq_drum[cursor_y_drum][cursor_x_drum] = false;
  }

  seq_drum_kick = "";
  seq_drum_snare3 = "";
  seq_drum_snare4 = "";
  seq_drum_hihat1 = "";
  seq_drum_hihat2 = "";
  seq_drum_clap1 = "";
  seq_drum_water1 = "";
  seq_drum_snap1 = "";
  for (int i = 0; i < 16; i++) {

    if (seq_drum[0][i]) {
      seq_drum_kick += "/";
    } else if (seq_drum[0][i] == 0) {
      seq_drum_kick += "-";
    }

    if (seq_drum[1][i]) {
      seq_drum_snare3 += "\\";
    } else if (seq_drum[1][i] == 0) {
      seq_drum_snare3 += "-";
    }

    if (seq_drum[2][i]) {
      seq_drum_snare4 += "|";
    } else if (seq_drum[2][i] == 0) {
      seq_drum_snare4 += "-";
    }
    if (seq_drum[3][i]) {
      seq_drum_hihat1 += "O";
    } else if (seq_drum[3][i] == 0) {
      seq_drum_hihat1 += "-";
    }
    if (seq_drum[4][i]) {
      seq_drum_hihat2 += "N";
    } else if (seq_drum[4][i] == 0) {
      seq_drum_hihat2 += "-";
    }
    if (seq_drum[5][i]) {
      seq_drum_clap1 += "<";
    } else if (seq_drum[5][i] == 0) {
      seq_drum_clap1 += "-";
    }
    if (seq_drum[6][i]) {
      seq_drum_water1 += ">";
    } else if (seq_drum[6][i] == 0) {
      seq_drum_water1 += "-";
    }
    if (seq_drum[7][i]) {
      seq_drum_snap1 += "#";
    } else if (seq_drum[7][i] == 0) {
      seq_drum_snap1 += "-";
    }
  }
}

void set_freq() {

  snd00.setFreq((float)snd00_SAMPLERATE / (float)snd00_NUM_CELLS);
  snd01.setFreq((float)snd01_SAMPLERATE / (float)snd01_NUM_CELLS);
  snd02.setFreq((float)snd02_SAMPLERATE / (float)snd02_NUM_CELLS);
  snd03.setFreq((float)snd03_SAMPLERATE / (float)snd03_NUM_CELLS);
  snd04.setFreq((float)snd04_SAMPLERATE / (float)snd04_NUM_CELLS);
  snd05.setFreq((float)snd05_SAMPLERATE / (float)snd05_NUM_CELLS);
  snd06.setFreq((float)snd06_SAMPLERATE / (float)snd06_NUM_CELLS);
  snd07.setFreq((float)snd07_SAMPLERATE / (float)snd07_NUM_CELLS);
}
