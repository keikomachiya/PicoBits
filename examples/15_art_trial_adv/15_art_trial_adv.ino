/**************************************************************************
 * 15_art_trial_adv for PicoBits（分岐型クラシック3分割UI『アート裁判』ADV）
 *
 * 1. 冒頭プロローグ（タイプライター演出）→ ジャジャーン！タイトルグラフィック
 * 2. クラシック ADV の 3 分割レイアウト
 *      ・左上：証拠アート／法廷ビジュアル
 *      ・右上：コマンド選択（みる／きく／くらべる／はんけつ）
 *      ・下段：会話メッセージ＆3択分岐判決
 * 3. 「千円札模写事件」「イラスト盗用疑惑裁判」の 2 事件を収録し、
 *    あなたの判決によってエンディングが分岐します！
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include "ArtTrialTitle.h"

// レイアウト定数（240x240 クラシック 3 分割 ADV）
static constexpr int SCENE_X = 4,   SCENE_Y = 4,   SCENE_W = 136, SCENE_H = 118;
static constexpr int MENU_X  = 144, MENU_Y  = 4,   MENU_W  = 92,  MENU_H  = 118;
static constexpr int MSG_X   = 4,   MSG_Y   = 126, MSG_W   = 232, MSG_H   = 110;

static constexpr uint16_t COL_BG     = 0x0842;
static constexpr uint16_t COL_FRAME  = 0xFEA0; // 法廷ゴールド
static constexpr uint16_t COL_PANEL  = 0x10A4;
static constexpr uint16_t COL_HILITE = 0xB800; // 深いクリムゾン

// 効果音：タイプ音・カーソル音・ジャジャーン・木槌
void sfxTick()   { tone(PB_PIN_SPEAKER, 920, 12); }
void sfxMove()   { tone(PB_PIN_SPEAKER, 540, 22); }
void sfxOk()     { tone(PB_PIN_SPEAKER, 784, 45); }
void sfxGavel()  { tone(PB_PIN_SPEAKER, 140, 120); delay(150); tone(PB_PIN_SPEAKER, 120, 180); }

void playJajaanFanfare() {
  // ジャジャーン！法廷開廷ファンファーレ
  const uint16_t notes[] = { 392, 523, 659, 784 };
  const uint16_t durs[]  = { 110, 110, 120, 420 };
  for (int i = 0; i < 4; i++) {
    tone(PB_PIN_SPEAKER, notes[i], durs[i] - 15);
    delay(durs[i]);
  }
  noTone(PB_PIN_SPEAKER);
}

void waitPressA() {
  while (true) {
    pb.update();
    if (pb.wasPressed(PB_BTN_A)) { sfxOk(); return; }
    delay(15);
  }
}

// =========================================================================
// 1. 冒頭プロローグ（タイプライター風演出）→ ジャジャーン！タイトル画面
// =========================================================================
void runPrologueAndTitle() {
  const char* lines[] = {
    "アートは、時として危うさを\n伴う表現である。",
    "それは日常に疑いを投げかける\n強い表現であるがためである。",
    "しかし、それが芸術であるのか、\nまやかしの犯罪であるのか、\n判断することが、\n極めて明快でない場合がある。",
    "そう、それが『アート裁判』。\n\nあなたはそれを真の芸術か\nまやかしの犯罪かを\n見分けることができるか。"
  };

  tft.fillScreen(TFT_BLACK);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  for (int p = 0; p < 4; p++) {
    tft.fillScreen(TFT_BLACK);
    tft.drawFastHLine(16, 22, 208, 0x630C);
    tft.drawFastHLine(16, 206, 208, 0x630C);

    int x = 14, y = 48;
    const char* s = lines[p];
    bool skip = false;
    while (*s) {
      pb.update();
      if (pb.wasPressed(PB_BTN_A)) skip = true;
      if (*s == '\n') {
        x = 14;
        y += 26;
        s++;
        continue;
      }
      // UTF-8 1文字分のバイト数を判定して1文字ずつ表示
      int charLen = 1;
      uint8_t c = (uint8_t)*s;
      if ((c & 0xE0) == 0xC0) charLen = 2;
      else if ((c & 0xF0) == 0xE0) charLen = 3;
      else if ((c & 0xF8) == 0xF0) charLen = 4;

      char buf[5] = {0};
      memcpy(buf, s, charLen);
      tft.setCursor(x, y);
      tft.print(buf);
      x += (charLen == 1) ? 8 : 16;
      s += charLen;

      if (!skip) {
        if (charLen > 1) sfxTick();
        delay(55);
      }
    }

    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setCursor(142, 216);
    tft.print("▼ Aでつづく");
    tft.setFont(&fonts::lgfxJapanGothic_16);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    waitPressA();
  }

  // フラッシュ演出 ＋ ジャジャーン！ ＋ タイトルグラフィック！
  tft.fillScreen(TFT_WHITE);
  delay(80);
  tft.pushImage(0, 0, ART_TRIAL_TITLE_W, ART_TRIAL_TITLE_H, ART_TRIAL_TITLE);
  playJajaanFanfare();
  waitPressA();
}

// =========================================================================
// 2. クラシック 3 分割 ADV 描画ヘルパ
// =========================================================================
void drawBaseFrames() {
  tft.fillScreen(COL_BG);
  tft.fillRect(SCENE_X, SCENE_Y, SCENE_W, SCENE_H, TFT_BLACK);
  tft.drawRect(SCENE_X, SCENE_Y, SCENE_W, SCENE_H, COL_FRAME);

  tft.fillRect(MENU_X, MENU_Y, MENU_W, MENU_H, COL_PANEL);
  tft.drawRect(MENU_X, MENU_Y, MENU_W, MENU_H, COL_FRAME);

  tft.fillRect(MSG_X, MSG_Y, MSG_W, MSG_H, COL_PANEL);
  tft.drawRect(MSG_X, MSG_Y, MSG_W, MSG_H, COL_FRAME);
}

void showMessage(const char* speaker, const char* body, bool waitA = true) {
  tft.fillRect(MSG_X + 2, MSG_Y + 2, MSG_W - 4, MSG_H - 4, COL_PANEL);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_YELLOW, COL_PANEL);
  tft.setCursor(MSG_X + 8, MSG_Y + 7);
  tft.print(speaker);

  tft.setTextColor(TFT_WHITE, COL_PANEL);
  int y = MSG_Y + 26;
  const char* p = body;
  String line = "";
  while (true) {
    if (*p == '\n' || *p == '\0') {
      tft.setCursor(MSG_X + 8, y);
      tft.print(line);
      line = "";
      y += 18;
      if (*p == '\0') break;
    } else {
      line += *p;
    }
    p++;
  }
  if (waitA) {
    tft.setTextColor(TFT_CYAN, COL_PANEL);
    tft.setCursor(MSG_X + 190, MSG_Y + 90);
    tft.print("▼A");
    waitPressA();
  }
}

int chooseMenu(const char* title, const char* items[], int count) {
  int sel = 0;
  while (true) {
    tft.fillRect(MENU_X + 2, MENU_Y + 2, MENU_W - 4, MENU_H - 4, COL_PANEL);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(COL_FRAME, COL_PANEL);
    tft.setCursor(MENU_X + 8, MENU_Y + 7);
    tft.print(title);
    tft.drawFastHLine(MENU_X + 4, MENU_Y + 22, MENU_W - 8, COL_FRAME);

    for (int i = 0; i < count; i++) {
      int iy = MENU_Y + 28 + i * 21;
      if (i == sel) {
        tft.fillRect(MENU_X + 4, iy - 2, MENU_W - 8, 18, COL_HILITE);
        tft.setTextColor(TFT_WHITE, COL_HILITE);
        tft.setCursor(MENU_X + 8, iy);
        tft.print(">");
      } else {
        tft.setTextColor(TFT_LIGHTGREY, COL_PANEL);
        tft.setCursor(MENU_X + 8, iy);
        tft.print(" ");
      }
      tft.print(items[i]);
    }

    while (true) {
      pb.update();
      if (pb.wasPressed(PB_BTN_UP))   { sel = (sel + count - 1) % count; sfxMove(); break; }
      if (pb.wasPressed(PB_BTN_DOWN)) { sel = (sel + 1) % count;         sfxMove(); break; }
      if (pb.wasPressed(PB_BTN_A))    { sfxOk(); return sel; }
      delay(15);
    }
  }
}

// 3択判決ダイアログ（下段ウィンドウで選択）
int chooseVerdict(const char* prompt, const char* choices[3]) {
  int sel = 0;
  while (true) {
    tft.fillRect(MSG_X + 2, MSG_Y + 2, MSG_W - 4, MSG_H - 4, COL_PANEL);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_YELLOW, COL_PANEL);
    tft.setCursor(MSG_X + 8, MSG_Y + 7);
    tft.print(prompt);

    for (int i = 0; i < 3; i++) {
      int iy = MSG_Y + 28 + i * 24;
      if (i == sel) {
        tft.fillRect(MSG_X + 6, iy - 2, MSG_W - 12, 20, COL_HILITE);
        tft.setTextColor(TFT_WHITE, COL_HILITE);
        tft.setCursor(MSG_X + 10, iy + 1);
        tft.print("> ");
      } else {
        tft.setTextColor(TFT_LIGHTGREY, COL_PANEL);
        tft.setCursor(MSG_X + 10, iy + 1);
        tft.print("  ");
      }
      tft.print(choices[i]);
    }

    while (true) {
      pb.update();
      if (pb.wasPressed(PB_BTN_UP))   { sel = (sel + 2) % 3; sfxMove(); break; }
      if (pb.wasPressed(PB_BTN_DOWN)) { sel = (sel + 1) % 3; sfxMove(); break; }
      if (pb.wasPressed(PB_BTN_A))    { sfxGavel(); return sel; }
      delay(15);
    }
  }
}

// =========================================================================
// 3. 左上 証拠アート描画（事件1：千円札模写／事件2：類似イラスト比較）
// =========================================================================
void drawCase1Art(bool showBack) {
  tft.fillRect(SCENE_X + 2, SCENE_Y + 2, SCENE_W - 4, SCENE_H - 4, 0x2104);
  // 豪華な額縁
  tft.drawRect(14, 14, 116, 94, COL_FRAME);
  tft.fillRect(18, 18, 108, 86, 0x4208);

  if (!showBack) {
    // 表面：精密な緑色お札風作品
    tft.fillRect(26, 32, 92, 50, 0xB716);
    tft.drawRect(26, 32, 92, 50, 0x2342);
    tft.drawRect(30, 36, 84, 42, 0x44A5);
    tft.fillCircle(92, 57, 13, 0x8611); // 肖像シルエット
    tft.setFont(&fonts::Font2);
    tft.setTextColor(0x1241, 0xB716);
    tft.setCursor(34, 40);
    tft.print("1000");
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_YELLOW, 0x2104);
    tft.setCursor(16, 106);
    tft.print("証拠A: 額装された札");
  } else {
    // 裏面：真っ白＆サインだけ！
    tft.fillRect(26, 32, 92, 50, TFT_WHITE);
    tft.drawRect(26, 32, 92, 50, TFT_DARKGREY);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_RED, TFT_WHITE);
    tft.setCursor(44, 50);
    tft.print("片面・署名入");
    tft.setTextColor(TFT_CYAN, 0x2104);
    tft.setCursor(16, 106);
    tft.print("裏面は真っ白だ！");
  }
}

void drawCase2Art(bool compareOverlay) {
  tft.fillRect(SCENE_X + 2, SCENE_Y + 2, SCENE_W - 4, SCENE_H - 4, 0x18E3);
  // 左：元のイラスト
  tft.fillRect(10, 16, 56, 76, 0x3A9F);
  tft.fillCircle(38, 38, 12, TFT_YELLOW);
  tft.fillTriangle(14, 90, 38, 52, 62, 90, 0x05E4);
  tft.drawRect(10, 16, 56, 76, TFT_WHITE);

  // 右：話題の新作イラスト
  tft.fillRect(78, 16, 56, 76, 0x3A9F);
  tft.fillCircle(106, 38, 12, 0xFD20); // 少し色が違う
  tft.fillTriangle(82, 90, 106, 52, 130, 90, 0x05E4);
  tft.fillCircle(94, 72, 6, TFT_RED);  // 小物追加
  tft.drawRect(78, 16, 56, 76, TFT_WHITE);

  if (compareOverlay) {
    // 重ね合わせ一致ライン表示
    tft.drawLine(14, 90, 130, 90, TFT_RED);
    tft.drawRect(34, 34, 8, 8, TFT_RED);
    tft.drawRect(102, 34, 8, 8, TFT_RED);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_RED, 0x18E3);
    tft.setCursor(14, 100);
    tft.print("構図が 92% 一致!");
  } else {
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_WHITE, 0x18E3);
    tft.setCursor(18, 98);
    tft.print("原画     被告作");
  }
}

void drawCase3Art(bool showGrid) {
  tft.fillRect(SCENE_X + 2, SCENE_Y + 2, SCENE_W - 4, SCENE_H - 4, 0x10A4);
  // 古典名画の黄金額縁
  tft.drawRect(16, 12, 112, 84, COL_FRAME);
  tft.fillRect(20, 16, 104, 76, 0x3186);

  // 象徴的な「自由の旗と光」の抽象古典構図（清潔で力強いピラミッド構図）
  tft.fillTriangle(32, 88, 72, 26, 112, 88, 0x62CA); // 劇的な三角形構図
  tft.fillRect(70, 22, 3, 44, COL_FRAME);            // 旗竿
  tft.fillRect(73, 22, 10, 14, TFT_BLUE);            // 三色旗モチーフ
  tft.fillRect(83, 22, 10, 14, TFT_WHITE);
  tft.fillRect(93, 22, 10, 14, TFT_RED);
  tft.fillCircle(71, 44, 7, 0xFED5);                 // 象徴像のシルエット

  if (showGrid) {
    // デューラーの透視図法グリッド（計測の眼差し）
    for (int gx = 20; gx <= 124; gx += 13) tft.drawFastVLine(gx, 16, 76, TFT_CYAN);
    for (int gy = 16; gy <= 92;  gy += 15) tft.drawFastHLine(20, gy, 104, TFT_CYAN);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_CYAN, 0x10A4);
    tft.setCursor(12, 102);
    tft.print("透視グリッド計測中");
  } else {
    // 検閲スタンプ
    tft.fillRect(28, 46, 88, 22, TFT_RED);
    tft.drawRect(28, 46, 88, 22, TFT_WHITE);
    tft.setFont(&fonts::Font2);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_RED);
    tft.drawString("CENSORED", 72, 57);
    tft.setTextDatum(TL_DATUM);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_YELLOW, 0x10A4);
    tft.setCursor(14, 102);
    tft.print("税関・AIで検閲停止");
  }
}

// =========================================================================
// 4. 事件 1・事件 2 の本編進行とマルチエンディング（熱い法廷論戦版）
// =========================================================================
int playCase1() {
  drawBaseFrames();
  drawCase1Art(false);
  showMessage("【第1事件：紙幣アート裁判】",
              "ある画家が、お札そっくりの\n精密な絵を描いて店へ差し出し、\n食事や買い物と交換して生活した！");
  showMessage("被告の画家（冒頭陳述）",
              "『これはぼくのアート作品だ。\n1000と描いてあるが、後で収集家が\n2000円で買うかもしれないよ』と\n説明し、納得の上で交換したのだ！");
  showMessage("検察官（怒りの起訴！）",
              "ごまかしだ！通貨に紛らわしい紙切れを\n店で流通させれば造幣局も黙らん！\nアートを盾にした通貨模造罪だ！");

  bool checkedBack = false, heardArtist = false, checkedSize = false;
  const char* cmds[] = { "はかる", "きく", "うらがえす", "はんけつ" };

  while (true) {
    showMessage("コマンドを選んで調査しよう", "証拠の細部と被告の主張を\n確かめて『はんけつ』を下せ！", false);
    int c = chooseMenu("コマンド", cmds, 4);
    if (c == 0) {
      checkedSize = true;
      drawCase1Art(false);
      showMessage("証拠の精密計測！",
                  "よく測ると本物の紙幣とは\n大きさがわずかに違う！しかも\n機械印刷ではなく手描きの筆致だ！");
    } else if (c == 1) {
      heardArtist = true;
      showMessage("被告の魂の反論！",
                  "紙幣もただの紙切れなのに、\n総裁の印が価値を保証している。\n絵画も『作家のサイン』が価値を\n保証する――まったく同じ構造だ！");
      showMessage("検察官の反撃！",
                  "思想は面白い。だが一線を越えれば\n社会の信用システムが壊れる！\n法廷はギャラリーではないのだ！");
    } else if (c == 2) {
      checkedBack = true;
      drawCase1Art(true);
      showMessage("裏面の決定的な事実！",
                  "裏は真っ白！そこには作家の\n直筆サインと日付・作品番号だけ。\n偽札としてだまして使う気は\n微塵も感じられない……！");
    } else {
      const char* verdicts[3] = {
        "1. 真の芸術（無罪）",
        "2. まやかしの犯罪（有罪）",
        "3. 犯罪だが、芸術である！"
      };
      int v = chooseVerdict("あなたの判決は？", verdicts);
      if (v == 0) {
        showMessage("判決：真の芸術（無罪）！",
                    (checkedBack && checkedSize)
                        ? "大きさも異なり片面・直筆サイン入。\n通貨ではなく『価値と信用を問う\n美術作品』と認め無罪とした！"
                        : "細部の検証に議論は残ったが、\n紙幣とアートの同型性を問い直す\n表現の自由を法廷は認めた！");
      } else if (v == 1) {
        showMessage("判決：まやかしの犯罪！",
                    "どれほど鋭い問題提起であっても、\n実社会で通貨の代わりに交換する\n行為は法の秩序を揺るがす！\n厳格に有罪を言い渡した！");
      } else {
        showMessage("判決：犯罪だが、芸術！",
                    heardArtist
                        ? "法は『有罪』と断じた。だが\n『サインが価値を保証する』という\n法廷論争そのものが、美術史に\n残る最大の作品となった！！"
                        : "法と表現の矛盾をそのまま刻む\n衝撃の判決に、満員の傍聴席から\n大きなどよめきが湧き起こった！");
      }
      return v;
    }
  }
}

int playCase2() {
  drawBaseFrames();
  drawCase2Art(false);
  showMessage("【第2事件：イラスト盗用裁判】",
              "SNS で大バズりした新作イラストに\n『自分の絵のトレースでは？』と\n原作者から激しい抗議が起きた！");
  showMessage("原告のイラストレーター",
              "何日も悩んで生み出した構図を\n無断でなぞってバズるなんて！\nこれは創作ではなくただの盗用だ！");

  bool compared = false;
  const char* cmds[] = { "みる", "きく", "くらべる", "はんけつ" };

  while (true) {
    showMessage("コマンドを選んで調査しよう", "オマージュか、明白な盗用か？\n『くらべる』で検証しよう。", false);
    int c = chooseMenu("コマンド", cmds, 4);
    if (c == 0) {
      drawCase2Art(false);
      showMessage("2枚の作品を凝視",
                  "太陽の位置も山の傾きも瓜二つ。\nただ右の作品には赤いリンゴが\n加えられ、夕暮れの色調になっている。");
    } else if (c == 1) {
      showMessage("被告の作者（反論！）",
                  "美術史は名画の引用と再解釈の\n連続だ！先人の構図を借りつつ\n現代的な皮肉を込めたオマージュ\n作品であり、新しい表現なのだ！");
    } else if (c == 2) {
      compared = true;
      drawCase2Art(true);
      showMessage("グリッド重ね合わせ検証！",
                  "なんと主要ラインの座標が\n92% 完全一致！！偶然の一致とは\n到底言えず、下敷きにした上で\n上から描いた可能性が極めて高い！");
    } else {
      const char* verdicts[3] = {
        "1. 引用アート（無罪）",
        "2. 明白な盗用（有罪）",
        "3. 盗用だが、批評性あり"
      };
      int v = chooseVerdict("最終判決を下せ！", verdicts);
      if (v == 0) {
        showMessage("判決：引用アート（無罪）！",
                    "すべての文化は先人の引用から\n生まれる。新たな解釈と文脈が\n宿っていると法廷は判断した！");
      } else if (v == 1) {
        showMessage("判決：明白な盗用（有罪）！",
                    compared
                        ? "92% の輪郭一致が決定打！\n原作者の創作と権利を断固として\n守る厳正な有罪判決を下した！"
                        : "表現の根幹が酷似しており、\n引用のわくを超えた著作権侵害と\n厳しく認定した！");
      } else {
        showMessage("判決：盗用だが批評性あり",
                    "権利侵害は明白に有罪としつつ、\n『生成・複製時代のオリジナルとは\n何か』を突きつける問題作として\n激しい議論を巻き起こした！");
      }
      return v;
    }
  }
}

int playCase3() {
  drawBaseFrames();
  drawCase3Art(false);
  showMessage("【第3事件：名画と検閲の裁判】",
              "海外美術館の名画展を日本で開く\n直前、裸体や神話を描いた名作が\n税関と SNS の検閲で差し止められた！");
  showMessage("規制・検閲側の主張",
              "肌を露出した表現は公共の場や\nネット規約に反する！歴史的な\n名画だろうと例外は認められない！");

  bool checkedGrid = false, heardCurator = false;
  const char* cmds[] = { "はかる", "きく", "かんがえる", "はんけつ" };

  while (true) {
    showMessage("コマンドを選んで調査しよう", "歴史的文脈か、現代の配慮か？\n多角的に調べて判決を下せ！", false);
    int c = chooseMenu("コマンド", cmds, 4);
    if (c == 0) {
      checkedGrid = true;
      drawCase3Art(true);
      showMessage("デューラーの計測格子！",
                  "16世紀の画家デューラーは格子越しに\n裸婦を幾何学的に測って描いた。\n色目ではなく、人体と空間を学ぶ\n視覚の科学が背景にあるのだ！");
    } else if (c == 1) {
      heardCurator = true;
      showMessage("学芸員の熱い証言！",
                  "ドラクロワの『自由の女神』は\n生身の女性ではなく自由の象徴だ！\n海外写真家の税関訴訟でも\n芸術的文脈が重んじられてきた！");
      showMessage("学芸員（記号と二重性）",
                  "古典名画は、神話の白鳥などの\n『記号』に別の意味を重ねる二重性で\n想像力をひらく暗号として機能し、\nきわどい境界で芸術を成立させた！");
    } else if (c == 2) {
      drawCase3Art(false);
      showMessage("現代からの鋭い批評…",
                  "だが、そうした『見る・描く』美学は\n長いあいだ男性中心の社会構造の\nもとで成立してきたのでは？\nという現代の視点も無視できない。");
      showMessage("AI検閲と社会の境界",
                  "文脈を読めない AI が一律に消す\n危うさと、見る人の立場への配慮。\n芸術と社会の境界に、単純な\n正解は存在しない……！");
    } else {
      const char* verdicts[3] = {
        "1. 芸術の自由を認め展示",
        "2. 公共配慮で展示を制限",
        "3. 問いごと公開し対話へ"
      };
      int v = chooseVerdict("最終判決を下せ！", verdicts);
      if (v == 0) {
        showMessage("判決：展示を全面許可！",
                    (checkedGrid && heardCurator)
                        ? "美術史の文脈と視覚の科学を認定！\n画一的な検閲を退け、表現の自由を\n守り抜く歴史的判決となった！"
                        : "芸術表現への過度な規制を退け、\n展覧会の予定通りの開催を認めた！");
      } else if (v == 1) {
        showMessage("判決：配慮とゾーニング",
                    "作品の価値は認めつつも、誰もが\n目にする場では年齢区分や事前案内\nなどの配慮が必要と判断した！");
      } else {
        showMessage("判決：対話の場として公開",
                    "『なぜ検閲が起きるのか』という\n論点自体を解説パネルと共に展示！\n美術館を市民の対話の場へ変えた！");
      }
      return v;
    }
  }
}

void showEnding(int v1, int v2, int v3) {
  tft.fillScreen(0x0842);
  tft.drawRect(8, 8, 224, 224, COL_FRAME);

  const char* rankTitle;
  const char* rankDesc;
  int nuanceCount = (v1 == 2) + (v2 == 2) + (v3 == 2);
  int freeCount   = (v1 == 0) + (v2 == 0) + (v3 == 0);
  int strictCount = (v1 == 1) + (v2 == 1) + (v3 == 1);

  if (nuanceCount >= 2) {
    rankTitle = "称号：前衛アート判事";
    rankDesc  = "法と表現の狭間を見つめる\n鋭い批評眼の持ち主！\n芸術の危うさと深さを理解している。";
  } else if (freeCount == 3) {
    rankTitle = "称号：表現の自由の守護者";
    rankDesc  = "何よりも創作者の挑戦と歴史を\n信じ抜くアバンギャルドな名判事！";
  } else if (strictCount == 3) {
    rankTitle = "称号：鉄壁のルール検事";
    rankDesc  = "社会の秩序と見る人の権利を\n厳格に守る揺るぎない正義の番人！";
  } else {
    rankTitle = "称号：バランス派の名裁判長";
    rankDesc  = "証拠・文脈・社会への影響を\n冷静に見極め、3つの難事件に\n独自の答えを導き出した！";
  }

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_FRAME, 0x0842);
  tft.drawString("― 閉廷・あなたの評価 ―", 120, 40);

  tft.setTextColor(TFT_CYAN, 0x0842);
  tft.drawString(rankTitle, 120, 82);

  tft.setTextDatum(TL_DATUM);
  tft.setFont(&fonts::lgfxJapanGothic_12);
  tft.setTextColor(TFT_WHITE, 0x0842);
  int y = 112;
  String line = "";
  for (const char* p = rankDesc; ; p++) {
    if (*p == '\n' || *p == '\0') {
      tft.setCursor(20, y);
      tft.print(line);
      line = "";
      y += 20;
      if (*p == '\0') break;
    } else line += *p;
  }

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_YELLOW, 0x0842);
  tft.drawString("> Aボタンでもう一度プレイ", 120, 206);
  tft.setTextDatum(TL_DATUM);
  playJajaanFanfare();
  waitPressA();
}

void setup() {
  pb.begin();
  gpio_set_drive_strength(PB_PIN_SPEAKER, GPIO_DRIVE_STRENGTH_12MA);
}

void loop() {
  runPrologueAndTitle();
  int v1 = playCase1();
  int v2 = playCase2();
  int v3 = playCase3();
  showEnding(v1, v2, v3);
}
