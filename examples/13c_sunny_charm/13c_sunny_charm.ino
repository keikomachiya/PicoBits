/**************************************************************************
 * 13c_sunny_charm for PicoBits（100% 文字・AA てるてる坊主）
 *
 * 図形描画を一切使わず、100% 文字（アスキーアート／顔文字）だけで描く
 * シンプルなてるてる坊主です。環境光センサ（ALS-PT19: GP27）と
 * 温度センサ（MCP9700: GP26）、および A ボタンの願いに連動して表情が変わります。
 *
 * 文字の「意味」と「見た目」を掛け合わせた詩を具体詩（コンクリートポエトリー）と言いますが、
 * AAは文字の「意味」を消し線のパーツとして使ったネット文化で育まれた表現です。
 * 具体詩（コンクリートポエトリー）や、カリグラムやタイポグラフィなどに
 * 動きを加えたりしても面白いかもしれません。
 * 
 * 表情:
 *   ・Aで万歳  ：( ‘∀‘ ) ＋ \ | \/（万歳ポーズ＋キラキラ）
 *   ・びっくり ：1:(;º_º) 2:( 。-ω-) 3:(' ゜ω゜) 4:(し・ω・) を切替
 *   ・苦笑い   ：(WISH 20〜69%)            (; ^_^)
 *   ・バテた   ：(マイコン高温 >= 38℃ / 強い日差し / 外が暑い) (; *_*)
 *   ・雨 / 雪  ：(WISH < 20% / 9℃以下)     ("T . T) / (; >_<)
 *   ・睡眠     ：(暗い < 180)              ( --_-) ＋ Z（大）Z（中）z（小）
 *   ・屋外日差し：(明るい屋外 >= 1.8 V)    (  ^ ^ )
 *   ・WISH高い ：1:(〃・ω・〃) 2:( ´・ω・`) を切替
 *
 * 操作:
 *   ・十字キー 左 / 右 ：揺れに合わせて押すとブランコのように大きく揺れる
 *   ・A ボタン         ：あした晴れるように願いを込める（WISH 上昇＋効果音）
 *   ・B ボタン         ：願いをリセット
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>

static constexpr int LIGHT_PIN = 27;
static constexpr int TEMP_PIN  = 26;

static constexpr int   DARK_TH       = 180;    // これ未満は暗い（睡眠）
// ALS-PT19（可視光環境光センサ）の出力電圧（0.0〜3.3 V）のしきい値
static constexpr float OUTDOOR_V_TH      = 1.8f;   // 屋外の日差し目安（明るい屋外 ≈ 1.8 V 以上）
static constexpr float STRONG_V_TH       = 2.6f;   // 強い直射日光目安（バテた ≈ 2.6 V 以上）
static constexpr int   SHOCK_DELTA   = 350;    // 急激な光変化（びっくり）
static constexpr float HOT_TEMP_C        = 33.0f;  // 外気温がこれ以上は暑い（バテた）
static constexpr float CPU_HOT_TEMP_C    = 38.0f;  // マイコン温度がこれ以上は熱い（バテた）
static constexpr float COLD_TEMP_C       = 9.0f;   // これ以下は寒い（ブルブル震える）
static constexpr float SNOW_TEMP_C       = 0.0f;   // 0℃ 未満は雪（ゆき かな…?）
static constexpr float AIR_TEMP_OFFSET_C = -10.0f; // 基板・液晶の自己発熱補正（実測で微調整）
static constexpr float ADC_VREF_V        = 3.08f;  // PicoBits の ADC_VREF 実効電圧補正（RP2040 内蔵温度用）

LGFX_Sprite canvas(&tft);

float wish        = 25.0f;  // 晴れへの願いパワー 0..100（初期は「苦笑い」あたり）
float swayPhase   = 0.0f;   // 自然な微風の位相
float swayAngle   = 0.0f;   // 振り子角度（-1.05 .. +1.05）
float swayVel     = 0.0f;   // 振り子角速度
int prevLight     = -1;
int shockVariant  = 0;      // 0..3（びっくり 1〜4）
bool wasShock     = false;
uint32_t animTick = 0;
unsigned long wishAnimUntilMs  = 0;
unsigned long shockAnimUntilMs = 0;

int readLight() { return analogRead(LIGHT_PIN); }

// MCP9700E データシート標準式: 0℃ = 500mV, 10.0mV/℃（16回平均で安定化）
float readAirTempC() {
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(TEMP_PIN);
  float mv = (sum / 16.0f) * 3300.0f / 4095.0f;
  return (mv - 500.0f) / 10.0f + AIR_TEMP_OFFSET_C;
}

// RP2040 内蔵マイコンコア温度（8回平均・ADC_VREF 実効電圧補正）
float readCoreTempC() {
  float sum = 0.0f;
  for (int i = 0; i < 8; i++) sum += analogReadTemp(ADC_VREF_V);
  return sum / 8.0f;
}

const char* forecastLabel(float w) {
  if (w < 20.0f) return "あめ かな…?";
  if (w < 45.0f) return "くもり かな…?";
  if (w < 70.0f) return "はれる かな?";
  if (w < 92.0f) return "いい おてんき かな?";
  return "あーした、てんきになーれっ!!";
}

void drawFaceJP(const char* s, int centerX, int y) {
  canvas.setFont(&fonts::lgfxJapanGothic_16);
  int w = canvas.textWidth(s);
  canvas.drawString(s, centerX - w / 2, y);
  canvas.setFont(&fonts::AsciiFont8x16);
}

void drawTextGauge(int x, int y, const char* label, float ratio, uint16_t color) {
  if (ratio < 0.0f) ratio = 0.0f;
  if (ratio > 1.0f) ratio = 1.0f;
  const int bars = 10;
  int filled = (int)(ratio * bars + 0.5f);
  char line[32];
  snprintf(line, sizeof(line), "%s [", label);
  int pos = strlen(line);
  for (int i = 0; i < bars; i++) line[pos++] = (i < filled) ? '|' : '.';
  snprintf(line + pos, sizeof(line) - pos, "] %3d%%", (int)(ratio * 100.0f + 0.5f));
  canvas.setTextColor(color);
  canvas.drawString(line, x, y);
}

void setup() {
  pb.begin();
  analogReadResolution(12);
  canvas.setColorDepth(16);
  canvas.createSprite(240, 240);
}

void loop() {
  pb.update();

  int lightVal    = readLight();
  float lightVolt = ((float)lightVal * 3.3f) / 4096.0f; // 環境光センサ出力電圧（0.00〜3.30 V）
  float tempC   = readAirTempC();
  float coreC   = readCoreTempC();

  // 光の急変で「びっくり」
  if (prevLight >= 0 && abs(lightVal - prevLight) > SHOCK_DELTA) {
    shockAnimUntilMs = millis() + 1000;
  }
  prevLight = lightVal;

  // A: あした晴れるように願いを込める
  if (pb.wasPressed(PB_BTN_A)) {
    wish = min(100.0f, wish + 16.0f);
    wishAnimUntilMs = millis() + 1100;
    tone(PB_PIN_SPEAKER, 1046, 55);
    delay(50);
    tone(PB_PIN_SPEAKER, 1568, 70);
  }
  // B: 願いをリセット（雨モード確認にも便利）
  if (pb.wasPressed(PB_BTN_B)) {
    wish = 0.0f;
    wishAnimUntilMs = 0;
    tone(PB_PIN_SPEAKER, 392, 80);
  }

  // 時間経過で少しずつ願いがほどける
  wish = max(0.0f, wish - 0.03f);

  // 振り子物理（微風＋復元力＋減衰＋十字キー左右で共振！）
  swayPhase += 0.09f;
  if (swayPhase > 6.28318f) swayPhase -= 6.28318f;
  float breeze = sinf(swayPhase) * 0.008f;
  swayVel += -0.032f * swayAngle + breeze;
  if (pb.isPressed(PB_BTN_LEFT))  swayVel -= 0.022f;
  if (pb.isPressed(PB_BTN_RIGHT)) swayVel += 0.022f;
  swayVel *= 0.965f;
  swayAngle += swayVel;
  if (swayAngle > 1.05f)  { swayAngle = 1.05f;  swayVel *= -0.3f; }
  if (swayAngle < -1.05f) { swayAngle = -1.05f; swayVel *= -0.3f; }

  int s1 = (int)(swayAngle * 14.0f);
  int s2 = (int)(swayAngle * 28.0f);
  int s3 = (int)(swayAngle * 42.0f);
  int liftY = (int)(swayAngle * swayAngle * 10.0f); // 弧を描いて少し持ち上がる
  animTick++;

  unsigned long now = millis();
  bool isWishing = (now < wishAnimUntilMs);
  bool isBigSway = (fabsf(swayAngle) > 0.72f);
  bool isShock   = ((now < shockAnimUntilMs) || isBigSway) && !isWishing;
  if (isShock && !wasShock) {
    shockVariant = (shockVariant + 1) % 4;
  }
  wasShock = isShock;
  bool isDark    = (lightVal < DARK_TH);
  bool isCpuHot  = (coreC >= CPU_HOT_TEMP_C);
  bool isStrongSun = (lightVolt >= STRONG_V_TH);
  bool isOutdoor   = (lightVolt >= OUTDOOR_V_TH);
  bool isTired     = isCpuHot || isStrongSun || (tempC >= HOT_TEMP_C);
  bool isSnow    = (tempC < SNOW_TEMP_C);
  bool isCold    = (tempC <= COLD_TEMP_C);
  bool isRain    = (wish < 20.0f);

  // 9℃ 以下はブルブル小刻みに震える
  int shiver = isCold ? ((animTick & 1) ? -2 : 2) : 0;
  s2 += shiver;
  s3 += shiver;

  // --- 100% 純白キャンバス＋文字だけのシンプル表現（図形・雲・太陽なし） ---
  const uint16_t BG     = TFT_WHITE;
  const uint16_t INK    = 0x18E3;
  const uint16_t ACCENT = 0xC800;
  const uint16_t MUTED  = 0x6B4D;
  const uint16_t BLUE   = 0x1359;

  canvas.fillSprite(BG);

  // 最上部に WISH ゲージを配置
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  drawTextGauge(12, 6, "WISH", wish / 100.0f, (wish >= 70.0f) ? ACCENT : BLUE);

  // --- てるてる坊主本体は AsciiFont8x16（「\」が「¥」にならない等幅フォント） ---
  canvas.setFont(&fonts::AsciiFont8x16);

  // 画面中央基準 X（8px × 8文字 = 64px 幅 → 中央寄せ cx = 92）
  const int cx = 92;
  const int stringX = cx + 24; // 中央の「|」

  // 吊り糸「|」（最上段を削除し 3 本で上から弧を描いて揺れが広がる）
  canvas.setTextColor(MUTED);
  canvas.drawString("|", stringX + s1 / 2, 28 - liftY / 4);
  canvas.drawString("|", stringX + s1,     46 - liftY / 2);
  canvas.drawString("|", stringX + s2,     64 - liftY);

  // 顔・胴体・スカート
  const int faceY = 82 - liftY;
  const int faceX = cx + s2;
  const int faceCenterX = stringX + s2 + 4;
  canvas.setTextColor(INK);

  const char* msg = "あした はれるかな?";
  uint16_t msgCol = INK;

  if (isWishing) {
    // 万歳: ( ‘∀‘ )
    drawFaceJP("( ‘∀‘ )", faceCenterX, faceY);
    msg = "あーした、てんきになーれ!";
    msgCol = ACCENT;
  } else if (isShock) {
    // びっくり 1〜4（発生ごとに切り替わる）
    if (shockVariant == 0) {
      // びっくり1: (;º_º) を AsciiFont8x16 + 上付き「o」でくっきり描画
      canvas.drawString("(; _ )", faceX, faceY);
      canvas.setFont(&fonts::Font0);
      canvas.drawString("o", faceX + 17, faceY + 1);
      canvas.drawString("o", faceX + 33, faceY + 1);
      canvas.setFont(&fonts::AsciiFont8x16);
    } else if (shockVariant == 1) {
      // びっくり2
      drawFaceJP("( 。-ω-)", faceCenterX, faceY);
    } else if (shockVariant == 2) {
      // びっくり3
      drawFaceJP("(' ゜ω゜)", faceCenterX, faceY);
    } else {
      // びっくり4
      drawFaceJP("(し・ω・)", faceCenterX, faceY);
    }
    msg = isBigSway ? "うわっ! すごい ゆれる!" : "びっくり! どうしたの?";
    msgCol = ACCENT;
  } else if (isDark) {
    // 睡眠: ( --_-)
    canvas.drawString("( --_-)", faceX + 4, faceY);
    msg = "おやすみ… (くらく なったよ)";
    msgCol = MUTED;
  } else if (isTired) {
    // バテた: (; *_*)
    canvas.drawString("(; *_*)", faceX + 4, faceY);
    if (isCpuHot)         msg = "あたまが あついよ… ねかせて";
    else if (isStrongSun) msg = "そとは まぶしい! ひざし つよい…";
    else                  msg = "あつくて バテたよ…";
    msgCol = ACCENT;
  } else if (isRain) {
    // 雨 / 雪: ("T . T)
    canvas.drawString("(\"T . T)", faceX - 4, faceY);
    if (isSnow)      msg = "ゆき かな…? Aで ねがって!";
    else if (isCold) msg = "さむいね、ゆき かな…?";
    else             msg = "あめ かな…? Aで ねがってっ!";
    msgCol = BLUE;
  } else if (isCold) {
    // 9℃ 以下は寒くてブルブル震える＋雪が舞う
    canvas.drawString("(; >_<)", faceX + 4, faceY);
    msg = isSnow ? "ゆき かな…? Aで ねがって!" : "さむいね、ゆき かな…?";
    msgCol = BLUE;
  } else if (isOutdoor) {
    // 明るい屋外の日差し
    canvas.drawString("(  ^ ^ )", faceX, faceY);
    msg = "そと かな? いい ひざしっ!";
    msgCol = ACCENT;
  } else if (wish >= 70.0f) {
    // WISHが高いとき 1 / 2（約3秒ごとに切替）
    if (((animTick / 60) % 2) == 0) {
      drawFaceJP("(〃・ω・〃)", faceCenterX, faceY);
    } else {
      drawFaceJP("( ´・ω・`)", faceCenterX, faceY);
    }
    msg = forecastLabel(wish);
    msgCol = ACCENT;
  } else {
    // 苦笑い: (; ^_^)
    canvas.drawString("(; ^_^)", faceX + 4, faceY);
    msg = forecastLabel(wish);
    msgCol = BLUE;
  }

  // 胴体とスカート（Aで万歳 \ | \/ 、通常 / | \ ）
  canvas.setTextColor(INK);
  canvas.drawString(isWishing ? " \\ | \\/" : " / | \\", cx + s2, 100 - liftY);
  canvas.drawString("/L/\\_\\", cx + s3, 118 - liftY);

  // 雨 / 雪モード時の文字の雨粒・雪粒（9℃ 以下はふわっと雪を降らせる）
  if ((isCold || isRain || isSnow) && !isDark && !isWishing && !isShock) {
    if (isCold || isSnow) {
      int sy = (animTick * 2) % 140;
      int drift = (int)(sinf(swayPhase * 1.2f) * 5.0f);
      canvas.setTextColor(MUTED);
      canvas.drawString("*", 22  + drift, 26 + ((sy + 8)   % 140));
      canvas.drawString(".", 48  - drift, 26 + ((sy + 52)  % 140));
      canvas.drawString("*", 168 + drift, 26 + ((sy + 24)  % 140));
      canvas.drawString(".", 196 - drift, 26 + ((sy + 72)  % 140));
      canvas.drawString("*", 218 + drift, 26 + ((sy + 104) % 140));
      canvas.drawString(".", 68  + drift, 26 + ((sy + 114) % 140));
      if (isSnow) {
        canvas.drawString("*", 34  - drift, 26 + ((sy + 88) % 140));
        canvas.drawString("*", 182 + drift, 26 + ((sy + 48) % 140));
      }
    } else {
      int ry = (animTick * 4) % 140;
      canvas.setTextColor(BLUE);
      canvas.drawString("'", 28,  26 + ((ry + 10) % 140));
      canvas.drawString(",", 58,  26 + ((ry + 55) % 140));
      canvas.drawString("'", 184, 26 + ((ry + 30) % 140));
      canvas.drawString(",", 210, 26 + ((ry + 85) % 140));
    }
  }

  // 暗いときの「Z（大）・Z（中）・z（小）」
  if (isDark && !isWishing && !isShock) {
    int phase = (animTick / 8) % 4;
    int floatY = (int)(sinf(swayPhase * 1.4f) * 2.0f);
    canvas.setTextColor(MUTED);
    if (phase >= 1) {
      canvas.setFont(&fonts::lgfxJapanGothic_12);
      canvas.drawString("z", cx + 62 + s2, 72 - floatY);
    }
    if (phase >= 2) {
      canvas.setFont(&fonts::lgfxJapanGothic_16);
      canvas.drawString("Z", cx + 76 + s2, 54 - floatY);
    }
    if (phase >= 3) {
      canvas.setFont(&fonts::lgfxJapanGothic_24);
      canvas.drawString("Z", cx + 94 + s1, 28 - floatY);
    }
  }

  // A で願いを込めたときのキラキラ文字演出
  if (isWishing) {
    int twinkle = (animTick / 2) % 2;
    canvas.setFont(&fonts::AsciiFont8x16);
    canvas.setTextColor(ACCENT);
    canvas.drawString(twinkle ? "*" : "+", cx - 18 + s2, 66);
    canvas.drawString(twinkle ? "+" : "*", cx + 72 + s2, 62);
    canvas.drawString(twinkle ? "." : "*", cx - 22 + s3, 102);
    canvas.drawString(twinkle ? "*" : ".", cx + 76 + s3, 104);
  }

  // --- 下部ステータス（3行・文字のみ・シンプル） ---
  canvas.setFont(&fonts::lgfxJapanGothic_12);
  canvas.setTextColor(MUTED);
  canvas.drawString("------------------------------", 8, 172);

  canvas.setTextColor(msgCol);
  canvas.drawString(msg, 12, 186);

  char info[48];
  snprintf(info, sizeof(info), "L:%4d V:%4.2f A:%4.1f C:%4.1f", lightVal, lightVolt, tempC, coreC);
  canvas.setTextColor(INK);
  canvas.drawString(info, 12, 204);

  canvas.setTextColor(MUTED);
  canvas.drawString("左右:ゆらす A:ねがう B:リセット", 12, 222);

  canvas.pushSprite(0, 0);
  delay(45);
}
