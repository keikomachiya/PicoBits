//素材フォルダの中に利用した画像が入っています。
//画像をXBM形式に変換してSPlite.hに記述する事で
//画像を以下のように命令して表示しています。
//
//　tft.pushImage(X座標, Y座標, 画像の幅, 画像の高さ, 画像の名前);
//
//
#include <PicoBits.h>

//bitmap_data
#include "Splite.h"

#define swA 14 //A  GP15  User button A
#define swB 15 //B GP17  User button B
#define UP 4 //UP  GP2 Joystick-up
#define DOWN 7 //DOWM  GP18  Joystick-down
#define LEFT 6 //LEFT  GP16  Joystick-left
#define RIGHT 5 //RIGHT GP20  Joystick-right
#define CTRL 3 //CTRL  GP3 Joystick-center

int btnU;
int btnD;
int btnL;
int btnR;
int btnA;
int btnB;
int btnX;
int btnY;

float sjx;
float sjy;

float characterSize;  // キャラクターの正方形の一辺の長さ
float characterX;
float characterY;
float jumpForce;
float characterYSpeed;

  //ステージの位置と大きさ
int stage_x = 44;
int stage_y = 210;
int stage_w = 40;
int stage_h = 2;

//ジャンプ中の判定用
bool isJumping;

//画面サイズ
float w_width = 240;
float w_height = 240;

#define chara_width 16
#define chara_height 16

//キャラクターの左右の向き
bool r_direction = true;

//アニメーション処理用
float run_count;

void setup() {

  pinMode(swA, INPUT_PULLUP);
  pinMode(swB, INPUT_PULLUP);
  pinMode(UP, INPUT_PULLUP);
  pinMode(DOWN, INPUT_PULLUP);
  pinMode(LEFT, INPUT_PULLUP);
  pinMode(RIGHT, INPUT_PULLUP);

  tft.init();           // Init ST7789 240x240
  tft.setRotation(1);                         //画面回転
  tft.setTextSize(4);                           //テキスト表示サイズ
  tft.setSwapBytes(true);
  digitalWrite(13, HIGH);
  tft.fillScreen(TFT_BLACK);               //背景の塗りつぶし

  characterSize = 16;
  // 初期位置や速度の設定
  characterX = 240 / 2;
  characterY = 240 - characterSize;
  jumpForce = 6;
  characterYSpeed = 0;
  isJumping = false;
}

void loop() {
  tft.fillScreen(TFT_BLACK);

  btnU = digitalRead(UP);
  btnD = digitalRead(DOWN);
  btnL = digitalRead(LEFT);
  btnR = digitalRead(RIGHT);
  btnA = digitalRead(swA);
  btnB = digitalRead(swB);

//  if (btnL > 0 || btnR > 0) {
    if (btnL==0 && btnB==0) {
      sjx = -6;
    }else if (btnR==0 && btnB==0) {
      sjx = 6;
    }else if (btnL==0) {
      sjx = -2;
    }else if (btnR==0) {
      sjx = 2;
    }else{
      sjx = sjx + ((sjx*-1)/4);
    }

//  }

  //速度に応じてアニメーションの速度をかえる
  run_count += abs(sjx / 5.9);
  //アニメーション用のカウント
  if (run_count > 3) {
    run_count = 0;
  }

  if (sjx > 0.5 || sjx < -0.5) {
    characterX += sjx;
  }

  // キャラクターの垂直移動
  characterY += characterYSpeed;
  // 重力を加える
  characterYSpeed += 0.6;

  //画面の外に出ないようにする
  if (characterX < 0) {
    characterX = 0;
  }

  if (characterX + characterSize > 240) {
    characterX = 240 - characterSize;
  }

  if (characterY >= w_height - characterSize) {
    characterY = w_height - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }

  //btn0を押すとジャンプ
  if (btnA==0) {
    if (!isJumping) {
      characterYSpeed = -jumpForce;
      isJumping = true;
    }
  }
  //ステージに乗った時の処理
  if (characterX + characterSize > stage_x && characterX < stage_x + stage_w && characterY + characterSize >= stage_y - characterYSpeed && characterY + characterSize <= stage_y + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x+60 && characterX < stage_x+60 + stage_w && characterY + characterSize >= stage_y-30 - characterYSpeed && characterY + characterSize <= stage_y-30 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x+120 && characterX < stage_x+120 + stage_w && characterY + characterSize >= stage_y-60 - characterYSpeed && characterY + characterSize <= stage_y-60 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x+60 && characterX < stage_x+60 + stage_w && characterY + characterSize >= stage_y-90 - characterYSpeed && characterY + characterSize <= stage_y-90 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x && characterX < stage_x + stage_w && characterY + characterSize >= stage_y-120 - characterYSpeed && characterY + characterSize <= stage_y-120 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x+60 && characterX < stage_x+60 + stage_w && characterY + characterSize >= stage_y-150 - characterYSpeed && characterY + characterSize <= stage_y-150 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  if (characterX + characterSize > stage_x+120 && characterX < stage_x+120 + stage_w && characterY + characterSize >= stage_y-180 - characterYSpeed && characterY + characterSize <= stage_y-180 + stage_h && characterYSpeed > 0.0) {
    characterY = stage_y-30 - characterSize;
    characterYSpeed = 0;
    isJumping = false;
  }
  //  u8g2.clearBuffer();  // clear the internal memory

  if (sjx > 0.5 && !isJumping) {
    r_direction = true;
    if (run_count < 1) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run0_r);
    } else if (run_count < 2) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run2_r);
    } else if (run_count < 3) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run1_r);
    }
  } else if (sjx < -0.5 && !isJumping) {
    r_direction = false;
    if (run_count < 1) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run0_l);
    } else if (run_count < 2) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run2_l);
    } else if (run_count < 3) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_run1_l);
    }
  } else if (!isJumping) {
    if (r_direction) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_idle_r);
    } else {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_idle_l);
    }
  } else if (isJumping) {
    if (sjx > 0.5) {
      r_direction = true;
    } else if (sjx < -0.5) {
      r_direction = false;
    }
    if (r_direction) {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_jump_r);
    } else {
      tft.pushImage(characterX, characterY, chara_width, chara_height, c_jump_l);
    }
  }
  // ステージを描画
  tft.fillRect(stage_x, stage_y, stage_w, stage_h, TFT_BLUE);
  tft.fillRect(stage_x+60, stage_y-30, stage_w, stage_h, TFT_BLUE);
  tft.fillRect(stage_x+120, stage_y-60, stage_w, stage_h, TFT_BLUE);
  // tft.fillRect(stage_x+60, stage_y-90, stage_w, stage_h, TFT_BLUE);
  // tft.fillRect(stage_x, stage_y-120, stage_w, stage_h, TFT_BLUE);
  // tft.fillRect(stage_x+60, stage_y-150, stage_w, stage_h, TFT_BLUE);
  // tft.fillRect(stage_x+120, stage_y-180, stage_w, stage_h, TFT_BLUE);
  //u8g2.sendBuffer();  // transfer internal memory to the display
 delay(10);
}


void setup1() {
}
void loop1() {
}
