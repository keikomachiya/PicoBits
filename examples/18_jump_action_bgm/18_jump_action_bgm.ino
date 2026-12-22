//********************************************************************************
//*                                                                              *
//*   sanple code 09 jump game by Kei KOMACHIYA                                  *
//*   This code was forked from Rabbit pie by Ahihiko Taniguchi                  *
//*   Splite.hには、16x16のドット絵とメロディーの配列が用意されています。                 *
//*   16x16ピクセルのオリジナルのPNG画像をxbm（X BitMap）という形式に変換し、             *
//*   キャラクターをアニメーションさせることができます。変換には、                         *
//*   https://javl.github.io/image2cpp/                                          *
//*   などPNG画像をxbm（X BitMap）に変換するサイトを利用してください。                   *
//*                                                                              *
//*   Only for personal & educational use!                                       *
//*   (GPL-3.0 License)                                                          *
//*                                                                              *
//********************************************************************************
//CPU SPEED 133MHZ
#include <PicoBits.h>

//Bitmap and Merody Data
#include "Splite.h"

#define UP 4 //UP  GP2 Joystick-up
#define DOWN 7 //DOWM  GP18  Joystick-down
#define LEFT 6 //LEFT  GP16  Joystick-left
#define RIGHT 5 //RIGHT GP20  Joystick-right
#define CTRL 3 //CTRL  GP3 Joystick-center
#define swA 14 //A  GP15  User button A
#define swB 15 //B GP17  User button B

int btnU;
int btnD;
int btnL;
int btnR;
int btnA;
int btnB;
int btnC;

float sjx;
float sjy;

float characterSize;  // キャラクターの正方形の一辺の長さ
float characterX;
float characterY;
float jumpForce;
float characterYSpeed;

//ジャンプ中の判定用
bool isJumping;
//終了画面の判定用終了
bool isDying;
//ブロックの判定用終了
bool blockL=false;
bool blockR=false;
//画面サイズ
float w_width = 240;
float w_height = 240;

#define chara_width 16
#define chara_height 16

//キャラクターの左右の向き
bool r_direction = true;

//アニメーション処理用
float run_count;
int Mcnt=0;

float enemySize;  // エネミーの正方形の一辺の長さ
float enemyX;
float enemyY;
float enemyAmount = 0.6;    // how many speed to move the enemy by
bool enemy = true;

float mushroomSize;  // キノコの正方形の一辺の長さ
float mushroomX;
float mushroomY;
float mushroomForce;
float mushroomYSpeed;
float mushAmount = 0.6;    // how many speed to move the enemy by
bool mush = false;

//ステージの位置と大きさ
int stage_x = 16;
int stage_y = 210;
int stage_w = 46;
int stage_h = 4;

//sound
int sound_flg = 0;
const int buzzerPin = 2;

// 各音の長さ（ミリ秒）
const int noteDuration = 100;

void setup() {

  pinMode(swA, INPUT_PULLUP);
  pinMode(swB, INPUT_PULLUP);
  pinMode(UP, INPUT_PULLUP);
  pinMode(DOWN, INPUT_PULLUP);
  pinMode(CTRL, INPUT_PULLUP);
  pinMode(LEFT, INPUT_PULLUP);
  pinMode(RIGHT, INPUT_PULLUP);

  // Use this initializer (uncomment) if using a 1.3" or 1.54" 240x240 TFT:
  tft.init();           // Init ST7789 240x240
  tft.fillScreen(TFT_BLACK);       //背景の塗りつぶし
  tft.setRotation(1);              //画面回転
  tft.setTextSize(4);              //テキストサイズ
  tft.setSwapBytes(true);
  digitalWrite(13, HIGH);          //TFTのバックライトを点灯

  characterSize = 16;
  // 初期位置や速度の設定
  characterX = 0;//240 / 2;
  characterY = 0;//240 - characterSize;
  jumpForce = 6;
  characterYSpeed = 0;
  isJumping = false;
  isDying = false;

  enemySize = 16;
  enemyX = 120;
  enemyY = 120-16;
}

void loop() {
  //tft.fillScreen(TFT_BLACK);

  btnU = digitalRead(UP);
  btnD = digitalRead(DOWN);
  btnL = digitalRead(LEFT);
  btnR = digitalRead(RIGHT);
  btnA = digitalRead(swA);
  btnB = digitalRead(swB);
  btnC = digitalRead(CTRL);

  //  sjx = map(joy_x, 0, 1023, -40, 40);
  //  sjy = map(joy_y, 0, 1023, -40, 40);
  //  sjx = sjx / 10.0;
  //sjx = sjx - 0.1;

  tft.fillRect(characterX, characterY, characterSize, characterSize, TFT_BLACK);

  if (btnC==0){
    resetFunc();
  }
//  if (btnL > 0 || btnR > 0) {
    if (btnL==0 && btnB==0 && isJumping==false) {
      sjx = -4;
    }else if (btnR==0 && btnB==0 && isJumping==false) {
      sjx = 4;
    }else if (btnL==0 && btnB==0) {
      sjx = -3;
    }else if (btnR==0 && btnB==0) {
      sjx = 3;
    }else if (btnL==0) {
      sjx = -2;
    }else if (btnR==0) {
      sjx = 2;
    }else{
      sjx = sjx + ((sjx*-1)/10);
    }

//  }

  //速度に応じてアニメーションの速度をかえる
  run_count += abs(sjx/5.9);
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

  if (!isDying) {
    if (characterY >= w_height - characterSize) {
      characterY = w_height - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
  }

 //キノコ画面の外に出ないようにする
  if (mushroomX < 0) {
    mushroomX = 0;
  }

  if (mushroomX + characterSize > 240) {
    mushroomX = 240 - characterSize;
  }  

  if (mushroomY >= w_height - characterSize) {
    mushroomY = w_height - characterSize;
    mushroomYSpeed = 0;
  }
  
  //btn0を押すとジャンプ
  if (btnA==0) {
    if (!isJumping) {
      characterYSpeed = -jumpForce;
      isJumping = true;
    }
  }

  if (!isDying) {
    
    //ステージに乗った時の処理
    if (characterX + characterSize > stage_x && characterX < stage_x + stage_w && characterY + characterSize >= stage_y - characterYSpeed && characterY + characterSize <= stage_y + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x+80 && characterX < stage_x+80 + stage_w && characterY + characterSize >= stage_y-30 - characterYSpeed && characterY + characterSize <= stage_y-30 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-30 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x+160 && characterX < stage_x+160 + stage_w && characterY + characterSize >= stage_y-60 - characterYSpeed && characterY + characterSize <= stage_y-60 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-60 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x+80 && characterX < stage_x+80 + stage_w && characterY + characterSize >= stage_y-90 - characterYSpeed && characterY + characterSize <= stage_y-90 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-90 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x && characterX < stage_x + stage_w && characterY + characterSize >= stage_y-120 - characterYSpeed && characterY + characterSize <= stage_y-120 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-120 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x+80 && characterX < stage_x+80 + 16 && characterY + characterSize >= stage_y-150 - characterYSpeed && characterY + characterSize <= stage_y-150 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-150 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (blockR && characterX + characterSize > stage_x+80+16 && characterX < stage_x+80 + 32 && characterY + characterSize >= stage_y-150 - characterYSpeed && characterY + characterSize <= stage_y-150 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-150 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
    if (characterX + characterSize > stage_x+160 && characterX < stage_x+160 + stage_w && characterY + characterSize >= stage_y-180 - characterYSpeed && characterY + characterSize <= stage_y-180 + stage_h && characterYSpeed > 0.0) {
      characterY = stage_y-180 - characterSize;
      characterYSpeed = 0;
      isJumping = false;
    }
  }
  //  u8g2.clearBuffer();  // clear the internal memory

  //以下、描画処理
  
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
    if (!isDying) {
      if (r_direction) {
        tft.pushImage(characterX, characterY, chara_width, chara_height, c_jump_r);
      } else {
        tft.pushImage(characterX, characterY, chara_width, chara_height, c_jump_l);
      }
    }else{

        tft.pushImage(characterX, characterY, chara_width, chara_height, c_die);
        drawtext(16, 112, "GAME OVER", TFT_WHITE);

        if(characterY >= 1000){
          tft.fillScreen(TFT_BLACK);
          delay(2000);
          resetFunc();
        }
    }
    
  }

  if(enemy == true){
    tft.fillRect(enemyX, enemyY, characterSize, characterSize, TFT_BLACK);
    // change the enemyX for next time through the loop:
    enemyX = enemyX + enemyAmount;
  
    // reverse the direction of the fading at the ends of the fade:
    if (enemyX <= 96 || enemyX >= 128) {
      enemyAmount = -enemyAmount;
    }
    tft.pushImage(enemyX, enemyY, chara_width, chara_height, e1_1);

    //エネミーを踏み殺す
    if(characterX <= enemyX + 16 && enemyX <= characterX + 16){
      if(characterY <= enemyY - 10 && enemyY <= characterY + 16){
        tft.pushImage(enemyX, enemyY, chara_width, chara_height, e1_2);
        delay(100);
        characterYSpeed = -0.6;
        isJumping = true;
        enemy = false;
        tft.fillRect(enemyX, enemyY, chara_width, chara_height, TFT_BLACK);
      }
    
    }
    //またはエネミーとの当たり判定
    if(characterX <= enemyX + 16 && enemyX <= characterX + 16){
      if(characterY > enemyY - 10 && characterY <= enemyY + 16 && enemyY <= characterY + 16){
        //当たった処理
        tft.pushImage(characterX, characterY, chara_width, chara_height, c_die);
        drawtext(16, 112, "GAME OVER", TFT_WHITE);
        sound_flg=1;
        characterYSpeed = -jumpForce;
        isJumping = true;
        isDying = true;

      }
    }

  }
    //ゴールの当たり判定
    if(characterX <= 200 + 16 && 200 <= characterX + 16){
      if(characterY <= 6 + 24 && 6 <= characterY + 16){
        //当たった処理
        tft.pushImage(characterX, characterY, chara_width, chara_height, c_idle_r);
        tft.pushImage(200, 6, 16, 24, goal_beacon);
        isJumping = false;
        drawtext(32, 90, "Mission", TFT_WHITE);
        drawtext(16, 126, "Complete!", TFT_WHITE);
        sound_flg=3;
        delay(3000);
        tft.fillScreen(TFT_BLACK);
        resetFunc();
      }
    }

  tft.pushImage(200, 5, 16, 24, goal_beacon);
  tft.drawRect(196, 1, 26, 26, TFT_BLUE);
  
  // ステージを描画
    //隠しブロックの当たり判定
    if(isJumping && !blockR){
      if(characterX <= stage_x+96 + 16 && stage_x+96 <= characterX + 10){
        if(characterY <= stage_y-134 && stage_y-150 <= characterY){
          tft.pushImage(stage_x+96, stage_y-150, chara_width, chara_height, b1);
          characterYSpeed = 0;
          blockR=true;
        }      
      }
    }
    if(blockR && Mcnt < 17){
          Mcnt++;
          tft.pushImage(stage_x+96, stage_y-150-Mcnt, chara_width, chara_height, i1);
          tft.pushImage(stage_x+96, stage_y-150, chara_width, chara_height, b1);
          delay(30);
      
    }
    //ブロックの当たり判定
    if(isJumping && !blockL){
      if(characterX <= stage_x+80 + 16 && stage_x+80 <= characterX + 16){
        if(characterY <= stage_y-134 && stage_y-150 <= characterY){
          tft.pushImage(stage_x+80, stage_y-150, chara_width, chara_height, b1);
          characterYSpeed = 0;
          blockL=true;
        }      
      }
    }
    if(!blockL){
      tft.pushImage(stage_x+80, stage_y-150, chara_width, chara_height, b0);
    }
  for (int i = 0; i <= 2; i++) {
//    tft.pushImage(stage_x+(16*i), stage_y, b1, chara_width, chara_height);
//    tft.pushImage(stage_x+(16*i)+80, stage_y-30, b1, chara_width, chara_height);
//    tft.pushImage(stage_x+(16*i)+160, stage_y-60, b1, chara_width, chara_height);
//    tft.pushImage(stage_x+(16*i)+80, stage_y-90, b1, chara_width, chara_height);
//    tft.pushImage(stage_x+(16*i), stage_y-120, b1, chara_width, chara_height);

    tft.pushImage(stage_x+(16*i)+160, stage_y-180, chara_width, chara_height, b2);
  }
  tft.fillRect(stage_x, stage_y, stage_w, stage_h, 35360);
  tft.fillRect(stage_x+80, stage_y-30, stage_w, stage_h, 35360);
  tft.fillRect(stage_x+160, stage_y-60, stage_w, stage_h, 35360);
  tft.fillRect(stage_x+80, stage_y-90, stage_w, stage_h, 35360);
  tft.fillRect(stage_x, stage_y-120, stage_w, stage_h, 35360);
//  tft.fillRect(stage_x+80, stage_y-150, stage_w, stage_h, TFT_BLUE);
//  tft.fillRect(stage_x+160, stage_y-180, stage_w, stage_h, TFT_BLUE);
  delay(20);
}

void drawtext(int X, int Y,char *text, uint16_t color) {
  tft.setCursor(X, Y);
  tft.setTextColor(color);
  tft.setTextWrap(true);
  tft.print(text);
}

void resetFunc () {
  characterSize = 16;
  // 初期位置や速度の設定
  characterX = 0;/// 2;
  characterY = 0;// - characterSize;
  jumpForce = 6;
  sjx=0;
  characterYSpeed = 0;
  isJumping = false;
  isDying = false;
  enemySize = 16;
  enemyX = 120;
  enemyY = 120-16;
  enemy = true;
  blockL=false;
  blockR=false;
  Mcnt=0;
  sound_flg=0;
  tft.fillScreen(TFT_BLACK);
  delay(2000);
}

void setup1() {
  pinMode(buzzerPin, OUTPUT);
  delay(1000);
}
void loop1() {
  if(sound_flg==0){
    // メロディーを演奏
    for (int i = 0; i < sizeof(melody) / sizeof(melody[0]); i++) {
      if (melody[i] == 0) {
        // 休符の場合、一定時間待つ
        delay(noteDuration);
      } else {
        // ブザーを鳴らす
        tone(buzzerPin, melody[i], noteDuration);
        delay(noteDuration);
      }
      if(sound_flg==1 || sound_flg==3){
        break;
      }
    }
  }
  if(sound_flg==1){
    // メロディーを演奏
    for (int i = 0; i < sizeof(die) / sizeof(die[0]); i++) {
      if (die[i] == 0) {
        // 休符の場合、一定時間待つ
        delay(noteDuration);
      } else {
        // ブザーを鳴らす
        tone(buzzerPin, die[i], noteDuration);
        delay(noteDuration);
      }
    }
    sound_flg=2;
  }else if(sound_flg==2){
    // メロディーを演奏
    for (int i = 0; i < sizeof(gameover) / sizeof(gameover[0]); i++) {
      if (gameover[i] == 0) {
        // 休符の場合、一定時間待つ
        delay(noteDuration/2);
      } else {
        // ブザーを鳴らす
        tone(buzzerPin, gameover[i], noteDuration);
        delay(noteDuration);
      }
    }
    sound_flg=0;
  }
  if(sound_flg==3){
    // メロディーを演奏
    for (int i = 0; i < sizeof(clear) / sizeof(clear[0]); i++) {
      if (clear[i] == 0) {
        // 休符の場合、一定時間待つ
        delay(noteDuration);
      } else {
        // ブザーを鳴らす
        tone(buzzerPin, clear[i], noteDuration);
        delay(noteDuration);
      }
    }
    sound_flg=0;
  }
}
