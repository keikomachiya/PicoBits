/* 20_alien_shooter_sound (ASTRO PIXEL) for PicoBits (v2: 差分マスク修正＋サウンド＋オープニング動画自動判別対応)
 *
 * ・起動時にSDカードを自動判別し、/demo_intro.avi（または /demo_240_30f_8k16b.avi）があれば
 *   オープニング動画を再生してからタイトル画面・ゲームへ移行します。
 * ・SDカード未搭載（Lite版）や動画ファイルが無い場合は、内蔵Flashのショート動画（IntroVideo.h）
 *   を自動再生してからタイトル画面へ移行します。
 * ・オープニング動画中は A / B ボタンでいつでもスキップ可能です。
 * ・GP2 スピーカーから効果音（発射音・行進音・爆発音・マザーシップ音）を出力します。
 */
#include <PicoBits.h>
#include <PicoBitsAVI.h>
#include "Splite.h"      // ドット絵・タイトル画像データ
#include "IntroVideo.h"  // SDカード無し（Lite版）用の内蔵ショートオープニング動画

#define UP    PB_PIN_JOY_UP
#define DOWN  PB_PIN_JOY_DOWN
#define LEFT  PB_PIN_JOY_LEFT
#define RIGHT PB_PIN_JOY_RIGHT
#define CTRL  PB_PIN_JOY_CENTER
#define swA   PB_PIN_BTN_A
#define swB   PB_PIN_BTN_B

// DISPLAY SETTINGS
#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 240
#define BG_COLOR      0x20EC
#define GREEN_COLOR   0x25CC

// Opening video settings
#define SD_INTRO_MAX_MS 18000UL

// Mothership
#define MOTHERSHIP_HEIGHT 7
#define MOTHERSHIP_WIDTH  16
#define MOTHERSHIP_SPEED  2
#define MOTHERSHIP_SPAWN_CHANCE 240
#define DISPLAY_MOTHERSHIP_BONUS_TIME 20

// Alien Settings
#define ALIEN_HEIGHT 8
#define NUM_ALIEN_COLUMNS 7
#define NUM_ALIEN_ROWS 3
#define X_START_OFFSET 12
#define SPACE_BETWEEN_ALIEN_COLUMNS 12
#define LARGEST_ALIEN_WIDTH 12
#define SPACE_BETWEEN_ROWS 16
#define INVADERS_DROP_BY 4
#define INVADERS_SPEED 24
#define INVADER_HEIGHT 8
#define EXPLOSION_GFX_WIDTH  13
#define EXPLOSION_GFX_HEIGHT 7
#define EXPLOSION_GFX_TIME   7
#define AMOUNT_TO_DROP_BY_PER_LEVEL 4
#define LEVEL_TO_RESET_TO_START_HEIGHT 4
#define ALIEN_X_MOVE_AMOUNT 2
#define CHANCEOFBOMBDROPPING 80
#define BOMB_HEIGHT 4
#define BOMB_WIDTH  2
#define MAXBOMBS    3
#define BOMB_EXPLOSION_TIME 4
#define CHANCE_OF_BOMB_DAMAGE_TO_LEFT_OR_RIGHT 20
#define CHANCE_OF_BOMB_PENETRATING_DOWN 1

// Player settings
#define TANKGFX_WIDTH  13
#define TANKGFX_HEIGHT 8
#define PLAYER_X_MOVE_AMOUNT 4
#define LIVES 3
#define PLAYER_EXPLOSION_TIME 10
#define PLAYER_Y_START 220
#define PLAYER_X_START 114
#define BASE_WIDTH 16
#define BASE_WIDTH_IN_BYTES 2
#define BASE_HEIGHT 8
#define BASE_Y 200
#define NUM_BASES 3

#define MISSILE_HEIGHT 4
#define MISSILE_WIDTH  2
#define MISSILE_SPEED  6

#define ACTIVE    0
#define EXPLODING 1
#define DESTROYED 2

struct GameObjectStruct {
  int16_t X;
  int16_t Y;
  int16_t PrevX;
  int16_t PrevY;
  uint8_t PrevW;
  uint8_t PrevH;
  bool    Drawn;
  uint8_t Status;
};

struct BaseStruct {
  GameObjectStruct Ord;
  uint8_t Gfx[16];
  bool Dirty;
};

struct AlienStruct {
  GameObjectStruct Ord;
  uint8_t ExplosionGfxCounter;
};

struct BombStruct {
  GameObjectStruct Ord;
  uint8_t ExplosionGfxCounter;
};

struct PlayerStruct {
  GameObjectStruct Ord;
  uint32_t Score;
  uint8_t  Lives;
  uint8_t  Level;
  uint8_t  AliensDestroyed;
  uint8_t  AlienSpeed;
  uint8_t  ExplosionGfxCounter;
};

AlienStruct  Alien[NUM_ALIEN_COLUMNS][NUM_ALIEN_ROWS];
AlienStruct  MotherShip;
BombStruct   AlienBomb[MAXBOMBS];
BaseStruct   Base[NUM_BASES];

static const int TOTAL_ALIENS = NUM_ALIEN_COLUMNS * NUM_ALIEN_ROWS;
const uint8_t AlienWidth[] = { 8, 11, 12 };

int8_t   AlienXMoveAmount = ALIEN_X_MOVE_AMOUNT;
int8_t   InvadersMoveCounter;
bool     AnimationFrame = false;

int8_t   MotherShipSpeed;
uint16_t MotherShipBonus;
int16_t  MotherShipBonusXPos;
uint8_t  MotherShipBonusCounter;
bool     MotherShipBonusWasShown = false;

PlayerStruct     Player;
GameObjectStruct Missile;

uint32_t HiScore = 0;
uint32_t LastShownScore = 0xFFFFFFFF;
uint8_t  LastShownLives = 0xFF;
bool     GameInPlay = false;
bool     TitleDrawn = false;

// 効果音用パラメータ（GP2圧電／薄型スピーカー）
const uint16_t MarchNotes[] = { 160, 140, 120, 100 };
uint8_t  MusicIndex = 0;
unsigned long SfxPriorityUntilMs = 0;

PicoBitsAVI introPlayer;

inline void playSfx(uint16_t freq, uint16_t durMs, bool highPriority = true) {
  unsigned long now = millis();
  if (!highPriority && now < SfxPriorityUntilMs) return;
  tone(PB_PIN_SPEAKER, freq, durMs);
  if (highPriority) {
    SfxPriorityUntilMs = now + durMs;
  }
}

inline void erasePrev(GameObjectStruct &obj) {
  if (obj.Drawn && obj.PrevW > 0 && obj.PrevH > 0) {
    tft.fillRect(obj.PrevX, obj.PrevY, obj.PrevW, obj.PrevH, BG_COLOR);
    obj.Drawn = false;
  }
}

inline void recordDrawn(GameObjectStruct &obj, int16_t x, int16_t y, uint8_t w, uint8_t h) {
  obj.PrevX = x;
  obj.PrevY = y;
  obj.PrevW = w;
  obj.PrevH = h;
  obj.Drawn = true;
}

void playIntroVideo() {
  bool opened = false;
  bool fromSD = false;

  introPlayer.setAudioGain(4.0f);
  if (pb.beginSD()) {
    const char* candidates[] = { "/alien_shooter_intro.avi", "/demo_intro.avi" };
    for (const char* path : candidates) {
      if (pb.storage.sd.exists(path)) {
        if (introPlayer.open(tft, pb.storage, path, PB_PIN_SPEAKER, true, false)) {
          opened = true;
          fromSD = true;
          break;
        }
      }
    }
  }

  if (!opened) {
    opened = introPlayer.openMemory(tft, INTRO_VIDEO_AVI, INTRO_VIDEO_SIZE, PB_PIN_SPEAKER, true, false);
  }
  if (!opened) return;

  unsigned long startMs = millis();
  while (introPlayer.isPlaying()) {
    pb.update();
    if (pb.wasPressed(PB_BTN_A) || pb.wasPressed(PB_BTN_B)) break;
    if (fromSD && (millis() - startMs >= SD_INTRO_MAX_MS)) break;
    if (!introPlayer.update()) break;
  }
  introPlayer.close();
  // tone() 用にスピーカー GPIO を通常出力へ戻す
  gpio_set_function(PB_PIN_SPEAKER, GPIO_FUNC_SIO);
  pinMode(PB_PIN_SPEAKER, OUTPUT);
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);

  delay(150);
  while (digitalRead(swA) == LOW || digitalRead(swB) == LOW) delay(10);
}

void ShowTitleScreen() {
  tft.fillScreen(BG_COLOR);
  // 星空の背景
  for (int i = 0; i < 36; i++) {
    int sx = (i * 53 + 17) % 236 + 2;
    int sy = (i * 37 + 11) % 232 + 4;
    tft.drawPixel(sx, sy, (i % 3 == 0) ? TFT_CYAN : TFT_WHITE);
  }
  // 装飾フレーム
  tft.drawRoundRect(8, 8, 224, 224, 8, 0x4A69);

  // アーケード風タイトルロゴ（影付き）
  tft.setFont(&fonts::Font4);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_RED, BG_COLOR);
  tft.drawString("ALIEN", 122, 42);
  tft.drawString("SHOOTER", 122, 70);
  tft.setTextColor(TFT_YELLOW, BG_COLOR);
  tft.drawString("ALIEN", 120, 40);
  tft.drawString("SHOOTER", 120, 68);

  // 得点テーブル（エイリアン実物カラースプライト＋配点）
  tft.drawFastHLine(28, 92, 184, 0x4A69);
  tft.setSwapBytes(true);
  tft.setFont(&fonts::Font2);
  tft.pushImage(58, 102, MOTHERSHIP_WIDTH, MOTHERSHIP_HEIGHT, MotherShipGfx);
  tft.setTextColor(TFT_MAGENTA, BG_COLOR);
  tft.drawString("=  ? MYSTERY", 138, 106);

  tft.pushImage(62, 122, 8, 8, InvaderTopGfx);
  tft.setTextColor(TFT_CYAN, BG_COLOR);
  tft.drawString("=  30 PTS", 132, 126);

  tft.pushImage(60, 140, 11, 8, InvaderMiddleGfx);
  tft.setTextColor(TFT_GREEN, BG_COLOR);
  tft.drawString("=  20 PTS", 132, 144);

  tft.pushImage(60, 158, 12, 8, InvaderBottomGfx);
  tft.setTextColor(TFT_ORANGE, BG_COLOR);
  tft.drawString("=  10 PTS", 132, 162);

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_YELLOW, BG_COLOR);
  tft.drawString("> Aボタンでスタート", 120, 194);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_LIGHTGREY, BG_COLOR);
  tft.drawString("Bボタン: オープニング再再生", 120, 218);
  tft.setTextDatum(TL_DATUM);
  TitleDrawn = true;
}

void setup1() {}
void loop1() {
  introPlayer.updateAudio();
}

void setup() {
  pb.begin();
  tft.setRotation(1);
  tft.setSwapBytes(true);
  tft.fillScreen(BG_COLOR);

  playIntroVideo();
  ShowTitleScreen();
}

void loop() {
  if (GameInPlay) {
    Physics();
    UpdateDisplay();
  } else {
    AttractScreen();
  }
  delay(20);
}

void AttractScreen() {
  if (!TitleDrawn) {
    ShowTitleScreen();
  }
  if (digitalRead(swB) == LOW) {
    while (digitalRead(swB) == LOW) delay(10);
    playIntroVideo();
    TitleDrawn = false;
    return;
  }
  if (digitalRead(swA) == LOW) {
    playSfx(880, 80, true);
    while (digitalRead(swA) == LOW) delay(10);
    GameInPlay = true;
    TitleDrawn = false;
    NewGame();
  }
}

void Physics() {
  if (Player.Ord.Status == ACTIVE) {
    AlienControl();
    MotherShipPhysics();
    PlayerControl();
    MissileControl();
    CheckCollisions();
  }
}

int GetScoreForAlien(int RowNumber) {
  switch (RowNumber) {
    case 0: return 30;
    case 1: return 20;
    default: return 10;
  }
}

void MotherShipPhysics() {
  if (MotherShip.Ord.Status == ACTIVE) {
    uint16_t ufoFreq = 450 + ((MotherShip.Ord.X & 7) * 55);
    playSfx(ufoFreq, 30, false);
    MotherShip.Ord.X += MotherShipSpeed;
    if (MotherShipSpeed > 0) {
      if (MotherShip.Ord.X >= SCREEN_WIDTH) MotherShip.Ord.Status = DESTROYED;
    } else {
      if (MotherShip.Ord.X + MOTHERSHIP_WIDTH < 0) MotherShip.Ord.Status = DESTROYED;
    }
  } else if (MotherShip.Ord.Status == DESTROYED) {
    if (random(MOTHERSHIP_SPAWN_CHANCE) == 1) {
      MotherShip.Ord.Status = ACTIVE;
      if (random(2) == 1) {
        MotherShip.Ord.X = SCREEN_WIDTH - 1;
        MotherShipSpeed = -MOTHERSHIP_SPEED;
      } else {
        MotherShip.Ord.X = -MOTHERSHIP_WIDTH + 1;
        MotherShipSpeed = MOTHERSHIP_SPEED;
      }
    }
  }
}

void PlayerControl() {
  if ((digitalRead(RIGHT) == LOW) && (Player.Ord.X + TANKGFX_WIDTH < SCREEN_WIDTH))
    Player.Ord.X += PLAYER_X_MOVE_AMOUNT;
  if ((digitalRead(LEFT) == LOW) && (Player.Ord.X > 0))
    Player.Ord.X -= PLAYER_X_MOVE_AMOUNT;
  if ((digitalRead(swA) == LOW) && (Missile.Status != ACTIVE)) {
    Missile.X = Player.Ord.X + (TANKGFX_WIDTH / 2);
    Missile.Y = PLAYER_Y_START - MISSILE_HEIGHT;
    Missile.Status = ACTIVE;
    playSfx(1200, 45, true);
  }
}

void MissileControl() {
  if (Missile.Status == ACTIVE) {
    Missile.Y -= MISSILE_SPEED;
    if (Missile.Y + MISSILE_HEIGHT < 18) {
      Missile.Status = DESTROYED;
    }
  }
}

void AlienControl() {
  if ((InvadersMoveCounter--) < 0) {
    bool Dropped = false;
    if ((RightMostPos() + AlienXMoveAmount >= SCREEN_WIDTH) || (LeftMostPos() + AlienXMoveAmount < 0)) {
      AlienXMoveAmount = -AlienXMoveAmount;
      Dropped = true;
    }

    if (MotherShip.Ord.Status != ACTIVE) {
      playSfx(MarchNotes[MusicIndex], 50, false);
      MusicIndex = (MusicIndex + 1) % 4;
    }

    for (int Across = 0; Across < NUM_ALIEN_COLUMNS; Across++) {
      for (int Down = 0; Down < NUM_ALIEN_ROWS; Down++) {
        if (Alien[Across][Down].Ord.Status == ACTIVE) {
          if (!Dropped)
            Alien[Across][Down].Ord.X += AlienXMoveAmount;
          else
            Alien[Across][Down].Ord.Y += INVADERS_DROP_BY;
        }
      }
    }
    InvadersMoveCounter = Player.AlienSpeed;
    AnimationFrame = !AnimationFrame;
  }
  if (random(CHANCEOFBOMBDROPPING) == 1)
    DropBomb();
  MoveBombs();
}

void MoveBombs() {
  for (int i = 0; i < MAXBOMBS; i++) {
    if (AlienBomb[i].Ord.Status == ACTIVE)
      AlienBomb[i].Ord.Y += 2;
  }
}

void DropBomb() {
  bool Free = false;
  uint8_t ActiveCols[NUM_ALIEN_COLUMNS];
  uint8_t BombIdx = 0;
  while (!Free && BombIdx < MAXBOMBS) {
    if (AlienBomb[BombIdx].Ord.Status == DESTROYED)
      Free = true;
    else
      BombIdx++;
  }
  if (!Free) return;

  uint8_t ActiveColCount = 0;
  for (uint8_t Columns = 0; Columns < NUM_ALIEN_COLUMNS; Columns++) {
    for (int8_t Row = NUM_ALIEN_ROWS - 1; Row >= 0; Row--) {
      if (Alien[Columns][Row].Ord.Status == ACTIVE) {
        ActiveCols[ActiveColCount++] = Columns;
        break;
      }
    }
  }
  if (ActiveColCount == 0) return;

  uint8_t ChosenColumn = ActiveCols[random(ActiveColCount)];
  for (int8_t Row = NUM_ALIEN_ROWS - 1; Row >= 0; Row--) {
    if (Alien[ChosenColumn][Row].Ord.Status == ACTIVE) {
      AlienBomb[BombIdx].Ord.Status = ACTIVE;
      AlienBomb[BombIdx].Ord.X = Alien[ChosenColumn][Row].Ord.X + (AlienWidth[Row] / 2) - 2 + random(0, 4);
      AlienBomb[BombIdx].Ord.Y = Alien[ChosenColumn][Row].Ord.Y + ALIEN_HEIGHT;
      AlienBomb[BombIdx].ExplosionGfxCounter = BOMB_EXPLOSION_TIME;
      break;
    }
  }
}

void BombCollisions() {
  for (int i = 0; i < MAXBOMBS; i++) {
    if (AlienBomb[i].Ord.Status == ACTIVE) {
      if (AlienBomb[i].Ord.Y >= SCREEN_HEIGHT) {
        AlienBomb[i].Ord.Status = DESTROYED;
      } else {
        if (Missile.Status == ACTIVE &&
            Collision(AlienBomb[i].Ord, BOMB_WIDTH, BOMB_HEIGHT, Missile, MISSILE_WIDTH, MISSILE_HEIGHT)) {
          AlienBomb[i].Ord.Status = EXPLODING;
          AlienBomb[i].ExplosionGfxCounter = BOMB_EXPLOSION_TIME;
          Missile.Status = DESTROYED;
          playSfx(600, 40, true);
        } else if (Collision(AlienBomb[i].Ord, BOMB_WIDTH, BOMB_HEIGHT, Player.Ord, TANKGFX_WIDTH, TANKGFX_HEIGHT)) {
          PlayerHit();
          AlienBomb[i].Ord.Status = DESTROYED;
        } else {
          BombAndBasesCollision(&AlienBomb[i]);
        }
      }
    }
  }
}

void BombAndBasesCollision(BombStruct *Bomb) {
  for (int i = 0; i < NUM_BASES; i++) {
    if (Collision(Bomb->Ord, BOMB_WIDTH, BOMB_HEIGHT, Base[i].Ord, BASE_WIDTH, BASE_HEIGHT)) {
      uint8_t X = (uint8_t)(Bomb->Ord.X - Base[i].Ord.X) >> 1;
      if (X > 7) X = 0;

      int8_t Bomb_Y = (Bomb->Ord.Y + BOMB_HEIGHT) - Base[i].Ord.Y;
      uint8_t Base_Y = 0;

      while ((Base_Y <= Bomb_Y) && (Base_Y < BASE_HEIGHT) && (Bomb->Ord.Status == ACTIVE)) {
        uint8_t Idx = (Base_Y * BASE_WIDTH_IN_BYTES) + (X >> 2);
        uint8_t BitIdx = X & 3;
        uint8_t Mask = (uint8_t)(0xC0 >> (BitIdx << 1));

        if (Base[i].Gfx[Idx] & Mask) {
          Mask = ~Mask;
          Base[i].Gfx[Idx] &= Mask;
          Base[i].Dirty = true;

          if (X > 0 && random(CHANCE_OF_BOMB_DAMAGE_TO_LEFT_OR_RIGHT)) {
            if (X != 4) Base[i].Gfx[Idx] &= (uint8_t)((Mask << 1) | 1);
            else Base[i].Gfx[Idx - 1] &= 0b11111110;
          }
          if (X < 7 && random(CHANCE_OF_BOMB_DAMAGE_TO_LEFT_OR_RIGHT)) {
            if (X != 3) Base[i].Gfx[Idx] &= (uint8_t)((Mask >> 1) | 128);
            else Base[i].Gfx[Idx + 1] &= 0b01111111;
          }
          if (random(CHANCE_OF_BOMB_PENETRATING_DOWN) == 0) {
            Bomb->Ord.Status = EXPLODING;
            Bomb->ExplosionGfxCounter = BOMB_EXPLOSION_TIME;
          }
        } else {
          Base_Y++;
        }
      }
    }
  }
}

void MissileAndBasesCollisions() {
  if (Missile.Status != ACTIVE) return;
  for (int i = 0; i < NUM_BASES; i++) {
    if (Collision(Missile, MISSILE_WIDTH, MISSILE_HEIGHT, Base[i].Ord, BASE_WIDTH, BASE_HEIGHT)) {
      uint8_t X = (uint8_t)(Missile.X - Base[i].Ord.X) >> 1;
      if (X > 7) X = 0;

      int8_t Missile_Y = Missile.Y - Base[i].Ord.Y;
      int8_t Base_Y = BASE_HEIGHT - 1;
      while ((Base_Y >= Missile_Y) && (Base_Y >= 0) && (Missile.Status == ACTIVE)) {
        uint8_t Idx = (Base_Y * BASE_WIDTH_IN_BYTES) + (X >> 2);
        uint8_t BitIdx = X & 3;
        uint8_t Mask = (uint8_t)(0b11000000 >> (BitIdx << 1));

        if (Base[i].Gfx[Idx] & Mask) {
          Mask = ~Mask;
          Base[i].Gfx[Idx] &= Mask;
          Base[i].Dirty = true;

          if (X > 0 && random(CHANCE_OF_BOMB_DAMAGE_TO_LEFT_OR_RIGHT)) {
            if (X != 4) Base[i].Gfx[Idx] &= (uint8_t)((Mask << 1) | 1);
            else Base[i].Gfx[Idx - 1] &= 0b11111110;
          }
          if (X < 7 && random(CHANCE_OF_BOMB_DAMAGE_TO_LEFT_OR_RIGHT)) {
            if (X != 3) Base[i].Gfx[Idx] &= (uint8_t)((Mask >> 1) | 128);
            else Base[i].Gfx[Idx + 1] &= 0b01111111;
          }
          if (random(CHANCE_OF_BOMB_PENETRATING_DOWN) == 0)
            Missile.Status = DESTROYED;
        } else {
          Base_Y--;
        }
      }
    }
  }
}

void PlayerHit() {
  Player.Ord.Status = EXPLODING;
  Player.ExplosionGfxCounter = PLAYER_EXPLOSION_TIME;
  Missile.Status = DESTROYED;
  playSfx(180, 260, true);
}

void CheckCollisions() {
  MissileAndAlienCollisions();
  MotherShipCollisions();
  MissileAndBasesCollisions();
  BombCollisions();
  AlienAndBaseCollisions();
}

uint8_t GetAlienBaseCollisionMask(int AlienX, int AlienW, int BaseX) {
  uint8_t LeftMask = 0xFF;
  uint8_t RightMask = 0xFF;
  if (AlienX > BaseX) {
    int DamageWidth = AlienX - BaseX;
    LeftMask = (DamageWidth >= 8) ? 0 : (LeftMask >> DamageWidth);
  }
  if (AlienX + AlienW < BaseX + (BASE_WIDTH / 2)) {
    int DamageWidth = (BaseX + (BASE_WIDTH / 2)) - (AlienX + AlienW);
    RightMask = (DamageWidth >= 8) ? 0 : (RightMask << DamageWidth);
  }
  return ~(LeftMask & RightMask);
}

void DestroyBase(GameObjectStruct *AlienObj, BaseStruct *BaseObj, uint8_t Mask, int BaseByteOffset) {
  int8_t Y = (AlienObj->Y + ALIEN_HEIGHT) - BaseObj->Ord.Y;
  if (Y > BASE_HEIGHT - 1) Y = BASE_HEIGHT - 1;
  for (; Y >= 0; Y--) {
    BaseObj->Gfx[(Y * 2) + BaseByteOffset] &= Mask;
  }
  BaseObj->Dirty = true;
}

void AlienAndBaseCollisions() {
  for (int row = NUM_ALIEN_ROWS - 1; row >= 0; row--) {
    for (int column = 0; column < NUM_ALIEN_COLUMNS; column++) {
      if (Alien[column][row].Ord.Status == ACTIVE) {
        for (int BaseIdx = 0; BaseIdx < NUM_BASES; BaseIdx++) {
          if (Collision(Alien[column][row].Ord, AlienWidth[row], ALIEN_HEIGHT, Base[BaseIdx].Ord, BASE_WIDTH, BASE_HEIGHT)) {
            uint8_t Mask = GetAlienBaseCollisionMask(Alien[column][row].Ord.X, AlienWidth[row], Base[BaseIdx].Ord.X);
            DestroyBase(&Alien[column][row].Ord, &Base[BaseIdx], Mask, 0);
            Mask = GetAlienBaseCollisionMask(Alien[column][row].Ord.X, AlienWidth[row], Base[BaseIdx].Ord.X + (BASE_WIDTH / 2));
            DestroyBase(&Alien[column][row].Ord, &Base[BaseIdx], Mask, 1);
          }
        }
      }
    }
  }
}

void MotherShipCollisions() {
  if ((Missile.Status == ACTIVE) && (MotherShip.Ord.Status == ACTIVE)) {
    if (Collision(Missile, MISSILE_WIDTH, MISSILE_HEIGHT, MotherShip.Ord, MOTHERSHIP_WIDTH, MOTHERSHIP_HEIGHT)) {
      MotherShip.Ord.Status = EXPLODING;
      MotherShip.ExplosionGfxCounter = EXPLOSION_GFX_TIME;
      Missile.Status = DESTROYED;
      playSfx(980, 150, true);
      switch (random(4)) {
        case 0: MotherShipBonus = 50;  break;
        case 1: MotherShipBonus = 100; break;
        case 2: MotherShipBonus = 150; break;
        default: MotherShipBonus = 300; break;
      }
      Player.Score += MotherShipBonus;
      MotherShipBonusXPos = constrain(MotherShip.Ord.X, 4, SCREEN_WIDTH - 64);
      MotherShipBonusCounter = DISPLAY_MOTHERSHIP_BONUS_TIME;
    }
  }
}

void MissileAndAlienCollisions() {
  for (int across = 0; across < NUM_ALIEN_COLUMNS; across++) {
    for (int down = 0; down < NUM_ALIEN_ROWS; down++) {
      if (Alien[across][down].Ord.Status == ACTIVE) {
        if (Missile.Status == ACTIVE) {
          if (Collision(Missile, MISSILE_WIDTH, MISSILE_HEIGHT, Alien[across][down].Ord, AlienWidth[down], INVADER_HEIGHT)) {
            Alien[across][down].Ord.Status = EXPLODING;
            Alien[across][down].ExplosionGfxCounter = EXPLOSION_GFX_TIME;
            Missile.Status = DESTROYED;
            playSfx(520 - down * 80, 70, true);
            Player.Score += GetScoreForAlien(down);
            Player.AliensDestroyed++;
            Player.AlienSpeed = (uint8_t)((1.0f - (Player.AliensDestroyed / (float)TOTAL_ALIENS)) * INVADERS_SPEED);
            if (Player.AliensDestroyed == TOTAL_ALIENS - 2)
              AlienXMoveAmount = (AlienXMoveAmount > 0) ? (ALIEN_X_MOVE_AMOUNT * 2) : -(ALIEN_X_MOVE_AMOUNT * 2);
            if (Player.AliensDestroyed == TOTAL_ALIENS - 1)
              AlienXMoveAmount = (AlienXMoveAmount > 0) ? (ALIEN_X_MOVE_AMOUNT * 3) : -(ALIEN_X_MOVE_AMOUNT * 3);
            if (Player.AliensDestroyed == TOTAL_ALIENS) {
              NextLevel(&Player);
              return;
            }
          }
        }
        if (Alien[across][down].Ord.Status == ACTIVE) {
          if (Collision(Player.Ord, TANKGFX_WIDTH, TANKGFX_HEIGHT, Alien[across][down].Ord, AlienWidth[down], ALIEN_HEIGHT) ||
              (Alien[across][down].Ord.Y + ALIEN_HEIGHT >= PLAYER_Y_START)) {
            PlayerHit();
            return;
          }
        }
      }
    }
  }
}

bool Collision(GameObjectStruct Obj1, uint8_t Width1, uint8_t Height1, GameObjectStruct Obj2, uint8_t Width2, uint8_t Height2) {
  return ((Obj1.X + Width1 > Obj2.X) && (Obj1.X < Obj2.X + Width2) &&
          (Obj1.Y + Height1 > Obj2.Y) && (Obj1.Y < Obj2.Y + Height2));
}

int RightMostPos() {
  int Largest = 0;
  for (int Across = NUM_ALIEN_COLUMNS - 1; Across >= 0; Across--) {
    for (int Down = 0; Down < NUM_ALIEN_ROWS; Down++) {
      if (Alien[Across][Down].Ord.Status == ACTIVE) {
        int RightPos = Alien[Across][Down].Ord.X + AlienWidth[Down];
        if (RightPos > Largest) Largest = RightPos;
      }
    }
    if (Largest > 0) return Largest;
  }
  return 0;
}

int LeftMostPos() {
  int Smallest = SCREEN_WIDTH * 2;
  for (int Across = 0; Across < NUM_ALIEN_COLUMNS; Across++) {
    for (int Down = 0; Down < NUM_ALIEN_ROWS; Down++) {
      if (Alien[Across][Down].Ord.Status == ACTIVE) {
        if (Alien[Across][Down].Ord.X < Smallest) Smallest = Alien[Across][Down].Ord.X;
      }
    }
    if (Smallest < SCREEN_WIDTH * 2) return Smallest;
  }
  return 0;
}

void UpdateDisplay() {
  tft.setFont(&fonts::Font0);
  tft.setTextSize(2);
  tft.setTextColor(TFT_YELLOW, BG_COLOR);

  if (MotherShipBonusCounter > 0) {
    if (!MotherShipBonusWasShown) {
      tft.fillRect(0, 0, SCREEN_WIDTH, 18, BG_COLOR);
      tft.setCursor(MotherShipBonusXPos, 2);
      tft.print(MotherShipBonus);
      MotherShipBonusWasShown = true;
    }
    MotherShipBonusCounter--;
    if (MotherShipBonusCounter == 0) {
      tft.fillRect(0, 0, SCREEN_WIDTH, 18, BG_COLOR);
      MotherShipBonusWasShown = false;
      LastShownScore = 0xFFFFFFFF;
      LastShownLives = 0xFF;
    }
  } else {
    if (Player.Score != LastShownScore) {
      tft.fillRect(8, 2, 96, 16, BG_COLOR);
      tft.setCursor(8, 2);
      tft.print(Player.Score);
      LastShownScore = Player.Score;
    }
    if (Player.Lives != LastShownLives) {
      tft.fillRect(SCREEN_WIDTH - 36, 2, 32, 16, BG_COLOR);
      tft.setCursor(SCREEN_WIDTH - 36, 2);
      tft.print(Player.Lives);
      LastShownLives = Player.Lives;
    }
  }

  for (int i = 0; i < MAXBOMBS; i++) {
    if (AlienBomb[i].Ord.Status == ACTIVE) {
      erasePrev(AlienBomb[i].Ord);
      tft.drawBitmap(AlienBomb[i].Ord.X, AlienBomb[i].Ord.Y, AlienBombGfx, BOMB_WIDTH, BOMB_HEIGHT, TFT_WHITE, BG_COLOR);
      recordDrawn(AlienBomb[i].Ord, AlienBomb[i].Ord.X, AlienBomb[i].Ord.Y, BOMB_WIDTH, BOMB_HEIGHT);
    } else if (AlienBomb[i].Ord.Status == EXPLODING) {
      erasePrev(AlienBomb[i].Ord);
      int16_t ex = AlienBomb[i].Ord.X - 5;
      int16_t ey = AlienBomb[i].Ord.Y - 1;
      tft.pushImage(ex, ey, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT, ExplosionGfx);
      recordDrawn(AlienBomb[i].Ord, ex, ey, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT);
      if (--AlienBomb[i].ExplosionGfxCounter == 0) {
        erasePrev(AlienBomb[i].Ord);
        AlienBomb[i].Ord.Status = DESTROYED;
      }
    } else {
      erasePrev(AlienBomb[i].Ord);
    }
  }

  for (int across = 0; across < NUM_ALIEN_COLUMNS; across++) {
    for (int down = 0; down < NUM_ALIEN_ROWS; down++) {
      AlienStruct &a = Alien[across][down];
      if (a.Ord.Status == ACTIVE) {
        if (a.Ord.Drawn && (a.Ord.PrevX != a.Ord.X || a.Ord.PrevY != a.Ord.Y)) {
          erasePrev(a.Ord);
        }
        const uint16_t* gfx = nullptr;
        switch (down) {
          case 0: gfx = AnimationFrame ? InvaderTopGfx : InvaderTopGfx2; break;
          case 1: gfx = AnimationFrame ? InvaderMiddleGfx : InvaderMiddleGfx2; break;
          default: gfx = AnimationFrame ? InvaderBottomGfx : InvaderBottomGfx2; break;
        }
        tft.pushImage(a.Ord.X, a.Ord.Y, AlienWidth[down], INVADER_HEIGHT, gfx);
        recordDrawn(a.Ord, a.Ord.X, a.Ord.Y, AlienWidth[down], INVADER_HEIGHT);
      } else if (a.Ord.Status == EXPLODING) {
        erasePrev(a.Ord);
        if (a.ExplosionGfxCounter > 0) {
          a.ExplosionGfxCounter--;
          tft.pushImage(a.Ord.X, a.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT, ExplosionGfx);
          recordDrawn(a.Ord, a.Ord.X, a.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT);
        } else {
          a.Ord.Status = DESTROYED;
        }
      } else {
        erasePrev(a.Ord);
      }
    }
  }

  if (Player.Ord.Status == ACTIVE) {
    if (Player.Ord.Drawn && (Player.Ord.PrevX != Player.Ord.X || Player.Ord.PrevY != Player.Ord.Y)) {
      erasePrev(Player.Ord);
    }
    tft.drawBitmap(Player.Ord.X, Player.Ord.Y, TankGfx, TANKGFX_WIDTH, TANKGFX_HEIGHT, GREEN_COLOR, BG_COLOR);
    recordDrawn(Player.Ord, Player.Ord.X, Player.Ord.Y, TANKGFX_WIDTH, TANKGFX_HEIGHT);
  } else if (Player.Ord.Status == EXPLODING) {
    erasePrev(Player.Ord);
    tft.pushImage(Player.Ord.X, Player.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT, ExplosionGfx);
    recordDrawn(Player.Ord, Player.Ord.X, Player.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT);
    if (--Player.ExplosionGfxCounter == 0) {
      erasePrev(Player.Ord);
      Player.Ord.Status = DESTROYED;
      LoseLife();
      return;
    }
  }

  if (Missile.Status == ACTIVE) {
    erasePrev(Missile);
    tft.drawBitmap(Missile.X, Missile.Y, MissileGfx, MISSILE_WIDTH, MISSILE_HEIGHT, TFT_WHITE, BG_COLOR);
    recordDrawn(Missile, Missile.X, Missile.Y, MISSILE_WIDTH, MISSILE_HEIGHT);
  } else {
    erasePrev(Missile);
  }

  if (MotherShip.Ord.Status == ACTIVE) {
    erasePrev(MotherShip.Ord);
    tft.pushImage(MotherShip.Ord.X, MotherShip.Ord.Y, MOTHERSHIP_WIDTH, MOTHERSHIP_HEIGHT, MotherShipGfx);
    recordDrawn(MotherShip.Ord, MotherShip.Ord.X, MotherShip.Ord.Y, MOTHERSHIP_WIDTH, MOTHERSHIP_HEIGHT);
  } else if (MotherShip.Ord.Status == EXPLODING) {
    erasePrev(MotherShip.Ord);
    if (MotherShip.ExplosionGfxCounter > 0) {
      MotherShip.ExplosionGfxCounter--;
      tft.pushImage(MotherShip.Ord.X + 1, MotherShip.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT, ExplosionGfx);
      recordDrawn(MotherShip.Ord, MotherShip.Ord.X + 1, MotherShip.Ord.Y, EXPLOSION_GFX_WIDTH, EXPLOSION_GFX_HEIGHT);
    } else {
      MotherShip.Ord.Status = DESTROYED;
    }
  } else {
    erasePrev(MotherShip.Ord);
  }

  for (int i = 0; i < NUM_BASES; i++) {
    if (Base[i].Ord.Status == ACTIVE) {
      tft.drawBitmap(Base[i].Ord.X, Base[i].Ord.Y, Base[i].Gfx, BASE_WIDTH, BASE_HEIGHT, GREEN_COLOR, BG_COLOR);
      Base[i].Dirty = false;
    }
  }
}

void PlayRewardMusic() {
  const uint16_t Notes[] = { 523, 659, 784, 1047 };
  for (int i = 0; i < 4; i++) {
    tone(PB_PIN_SPEAKER, Notes[i], 140);
    delay(170);
  }
  noTone(PB_PIN_SPEAKER);
}

void LoseLife() {
  Player.Lives--;
  if (Player.Lives > 0) {
    DisplayPlayerAndLives(&Player);
    for (int i = 0; i < MAXBOMBS; i++) {
      AlienBomb[i].Ord.Status = DESTROYED;
      AlienBomb[i].Ord.Drawn = false;
    }
    Missile.Status = DESTROYED;
    Missile.Drawn = false;
    Player.Ord.Status = ACTIVE;
    Player.Ord.X = PLAYER_X_START;
    Player.Ord.Drawn = false;
    LastShownScore = 0xFFFFFFFF;
    LastShownLives = 0xFF;
  } else {
    GameOver();
  }
}

void GameOver() {
  GameInPlay = false;
  tft.fillScreen(BG_COLOR);
  tft.setFont(&fonts::Font0);
  tft.setTextSize(2);
  tft.setTextColor(TFT_YELLOW, BG_COLOR);
  CentreText("Player 1", 64);
  CentreText("Game Over", 88);
  char buf[32];
  snprintf(buf, sizeof(buf), "Score %lu", (unsigned long)Player.Score);
  CentreText(buf, 112);
  if (Player.Score > HiScore) {
    CentreText("NEW HIGH SCORE!", 144);
    HiScore = Player.Score;
    PlayRewardMusic();
  }
  delay(2500);
  TitleDrawn = false;
}

void DisplayPlayerAndLives(PlayerStruct *P) {
  tft.fillScreen(BG_COLOR);
  tft.setFont(&fonts::Font0);
  tft.setTextSize(2);
  tft.setTextColor(TFT_YELLOW, BG_COLOR);
  char buf[32];
  CentreText("Player 1", 64);
  snprintf(buf, sizeof(buf), "Score %lu", (unsigned long)P->Score);
  CentreText(buf, 88);
  snprintf(buf, sizeof(buf), "Lives %u", P->Lives);
  CentreText(buf, 112);
  snprintf(buf, sizeof(buf), "Level %u", P->Level);
  CentreText(buf, 136);
  delay(1200);
  tft.fillScreen(BG_COLOR);
  P->Ord.X = PLAYER_X_START;
  P->Ord.Drawn = false;
  LastShownScore = 0xFFFFFFFF;
  LastShownLives = 0xFF;
}

void TitleText(const char *Text, int16_t Y) {
  int16_t w = (int16_t)strlen(Text) * 12;
  tft.setCursor((SCREEN_WIDTH - w) / 2, Y);
  tft.print(Text);
}

void CentreText(const char *Text, int16_t Y) {
  int16_t w = (int16_t)strlen(Text) * 12;
  tft.setCursor((SCREEN_WIDTH - w) / 2, Y);
  tft.print(Text);
}

void InitPlayer() {
  Player.Ord.Y = PLAYER_Y_START;
  Player.Ord.X = PLAYER_X_START;
  Player.Ord.Drawn = false;
  Player.Ord.Status = ACTIVE;
  Player.Lives = LIVES;
  Player.Level = 0;
  Player.Score = 0;
  Missile.Status = DESTROYED;
  Missile.Drawn = false;
}

void NextLevel(PlayerStruct *P) {
  for (int i = 0; i < MAXBOMBS; i++) {
    AlienBomb[i].Ord.Status = DESTROYED;
    AlienBomb[i].Ord.Drawn = false;
  }
  AnimationFrame = false;
  P->Level++;
  int YStart = ((P->Level - 1) % LEVEL_TO_RESET_TO_START_HEIGHT) * AMOUNT_TO_DROP_BY_PER_LEVEL;
  InitAliens(YStart);
  AlienXMoveAmount = ALIEN_X_MOVE_AMOUNT;
  P->AlienSpeed = INVADERS_SPEED;
  P->AliensDestroyed = 0;
  MotherShip.Ord.X = -MOTHERSHIP_WIDTH;
  MotherShip.Ord.Y = 20;
  MotherShip.Ord.Status = DESTROYED;
  MotherShip.Ord.Drawn = false;
  MotherShipBonusCounter = 0;
  MotherShipBonusWasShown = false;
  Missile.Status = DESTROYED;
  Missile.Drawn = false;
  randomSeed(micros());
  InitBases();
  DisplayPlayerAndLives(P);
}

void InitBases() {
  int Spacing = (SCREEN_WIDTH - (NUM_BASES * BASE_WIDTH)) / NUM_BASES;
  for (int i = 0; i < NUM_BASES; i++) {
    for (int DataIdx = 0; DataIdx < BASE_HEIGHT * BASE_WIDTH_IN_BYTES; DataIdx++) {
      Base[i].Gfx[DataIdx] = pgm_read_byte(BaseGfx + DataIdx);
    }
    Base[i].Ord.X = (i * Spacing) + (i * BASE_WIDTH) + (Spacing / 2);
    Base[i].Ord.Y = BASE_Y;
    Base[i].Ord.Status = ACTIVE;
    Base[i].Ord.Drawn = false;
    Base[i].Dirty = true;
  }
}

void NewGame() {
  tft.fillScreen(BG_COLOR);
  InitPlayer();
  NextLevel(&Player);
}

void InitAliens(int YStart) {
  for (int across = 0; across < NUM_ALIEN_COLUMNS; across++) {
    for (int down = 0; down < NUM_ALIEN_ROWS; down++) {
      Alien[across][down].Ord.X = X_START_OFFSET + (across * (LARGEST_ALIEN_WIDTH + SPACE_BETWEEN_ALIEN_COLUMNS)) + ((LARGEST_ALIEN_WIDTH - AlienWidth[down]) / 2);
      Alien[across][down].Ord.Y = YStart + (down * SPACE_BETWEEN_ROWS) + 32;
      Alien[across][down].Ord.Status = ACTIVE;
      Alien[across][down].Ord.Drawn = false;
      Alien[across][down].ExplosionGfxCounter = EXPLOSION_GFX_TIME;
    }
  }
}
