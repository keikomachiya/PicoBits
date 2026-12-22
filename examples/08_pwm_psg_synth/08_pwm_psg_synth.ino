/**************************************************************************
 * 08_pwm_psg_synth for PicoBits
 *
 * PWM 割り込みを使った 4 チャンネル疑似サウンドジェネレータ（PSG シンセ）です。
 * 矩形波・ノコギリ波・三角波・ノイズのスイープ（demo1）と
 * 4 パートのリズムパターン（demo2）を、液晶へリアルタイム表示しながら演奏します。
 * 演奏終了後は A ボタンで何度でも再再生できます。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include "hardware/pwm.h"
#include "hardware/irq.h"
#include "hardware/structs/rosc.h"

#define PWM_AUDIO      (PB_PIN_SPEAKER)
#define RANDOMBIT      (*((uint *)(ROSC_BASE + ROSC_RANDOMBIT_OFFSET)) & 1)

#define PWM_RANGE_BITS (10)
#define PWM_RANGE      (1 << PWM_RANGE_BITS)
#define NUM_PSG        (4)
#define PSG_VOL_MAX    (PWM_RANGE / NUM_PSG - 1)
#define SAMPLE_RATE    (F_CPU / PWM_RANGE)
#define OMEGA_UNIT     (FIXED_1_0 / SAMPLE_RATE)

#define FIXED_0_5      (0x40000000)
#define FIXED_1_0      (0x7fffffff)
typedef uint32_t fixed;

enum psg_type { OSC_SQUARE, OSC_SAW, OSC_TRI, OSC_NOISE };

struct psg_t {
  volatile fixed phi;
  fixed step;
  volatile int sound_vol;
  enum psg_type type;
};

static struct psg_t psg[NUM_PSG];

void psg_freq(int i, float freq) {
  if (i < NUM_PSG) psg[i].step = (fixed)(freq * (float)OMEGA_UNIT);
}

void psg_vol(int i, int value) {
  if (i < NUM_PSG) {
    if (value < 0) value = 0;
    if (value > PSG_VOL_MAX) value = PSG_VOL_MAX;
    psg[i].sound_vol = value;
  }
}

void psg_type(int i, enum psg_type type) {
  if (i < NUM_PSG) psg[i].type = type;
}

static inline uint psg_value(int i) {
  uint result = 0;
  if (i < NUM_PSG) {
    if (psg[i].type == OSC_SQUARE) {
      result = (psg[i].phi > FIXED_0_5) ? psg[i].sound_vol : 0;
    } else if (psg[i].type == OSC_SAW) {
      result = ((psg[i].phi >> (31 - PWM_RANGE_BITS)) * psg[i].sound_vol) >> PWM_RANGE_BITS;
    } else if (psg[i].type == OSC_TRI) {
      result = ((psg[i].phi >> (30 - PWM_RANGE_BITS)) * psg[i].sound_vol) >> PWM_RANGE_BITS;
      result = (result < (uint)psg[i].sound_vol) ? result : (uint)(psg[i].sound_vol * 2) - result;
    } else {
      result = RANDOMBIT * psg[i].sound_vol;
    }
  }
  return result;
}

static inline void psg_next() {
  for (int i = 0; i < NUM_PSG; i++) {
    psg[i].phi += psg[i].step;
    if (psg[i].phi > FIXED_1_0) psg[i].phi -= FIXED_1_0;
  }
}

void on_pwm_wrap() {
  uint sum = 0;
  pwm_clear_irq(pwm_gpio_to_slice_num(PWM_AUDIO));
  psg_next();
  for (int i = 0; i < NUM_PSG; i++) sum += psg_value(i);
  pwm_set_gpio_level(PWM_AUDIO, sum);
}

void psg_pwm_config() {
  gpio_set_function(PWM_AUDIO, GPIO_FUNC_PWM);
  gpio_set_drive_strength(PWM_AUDIO, GPIO_DRIVE_STRENGTH_12MA);
  uint slice_num = pwm_gpio_to_slice_num(PWM_AUDIO);
  pwm_clear_irq(slice_num);
  pwm_set_irq_enabled(slice_num, true);
  irq_set_exclusive_handler(PWM_IRQ_WRAP, on_pwm_wrap);
  irq_set_enabled(PWM_IRQ_WRAP, true);

  pwm_config config = pwm_get_default_config();
  pwm_config_set_clkdiv(&config, 1.0f);
  pwm_config_set_wrap(&config, PWM_RANGE);
  pwm_init(slice_num, &config, true);
}

void psg_all_vol(int value) {
  for (int i = 0; i < NUM_PSG; i++) psg_vol(i, value);
}

void psg_init() {
  for (int i = 0; i < NUM_PSG; i++) {
    psg[i].phi = 0;
    psg[i].step = 0;
    psg[i].sound_vol = 0;
    psg[i].type = OSC_SQUARE;
  }
  psg_pwm_config();
}

void showStage(const char* stageTitle, const char* waveName, const char* detail, uint16_t accent) {
  tft.fillScreen(0x0842);
  tft.fillRect(0, 0, 240, 34, accent);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, accent);
  tft.drawString(stageTitle, 120, 17);

  tft.setFont(&fonts::lgfxJapanGothic_24);
  tft.setTextColor(TFT_WHITE, 0x0842);
  tft.drawString(waveName, 120, 106);

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(accent, 0x0842);
  tft.drawString(detail, 120, 152);
  tft.setTextDatum(TL_DATUM);
}

void demo1() {
  psg_type(0, OSC_SQUARE);
  psg_type(1, OSC_SAW);
  psg_type(2, OSC_TRI);
  psg_type(3, OSC_NOISE);
  psg_all_vol(0);

  const char* names[3]  = { "矩形波 (SQUARE)", "ノコギリ波 (SAW)", "三角波 (TRIANGLE)" };
  const uint16_t cols[3] = { TFT_CYAN, TFT_YELLOW, TFT_GREEN };

  for (int j = 0; j < 3; j++) {
    showStage("DEMO 1 : 波形スイープ", names[j], "100Hz → 1600Hz", cols[j]);
    psg_vol(j, PSG_VOL_MAX); // 最大音量でくっきり鳴らす
    float f0 = 100.0f;
    for (int i = 0; i < 400; i++) {
      psg_freq(j, f0);
      f0 *= 1.007f;
      if (i % 16 == 0) {
        int bar = map(i, 0, 400, 0, 180);
        tft.drawRect(30, 190, 180, 16, cols[j]);
        tft.fillRect(32, 192, bar > 4 ? bar - 4 : 0, 12, cols[j]);
      }
      delay(3);
    }
    psg_vol(j, 0);
  }

  showStage("DEMO 1 : 波形スイープ", "ノイズ (NOISE)", "減衰エンベロープ", TFT_MAGENTA);
  for (int i = 10; i >= 0; i--) {
    psg_vol(3, (PSG_VOL_MAX * i * i) / 100);
    int bar = map(i, 0, 10, 0, 176);
    tft.fillRect(30, 190, 180, 16, 0x0842);
    tft.drawRect(30, 190, 180, 16, TFT_MAGENTA);
    tft.fillRect(32, 192, bar, 12, TFT_MAGENTA);
    delay(100);
  }
  psg_all_vol(0);
}

void demo2() {
  const int pat[4][17] = {
    {1,0,0,0, 1,0,1,0, 1,0,0,0, 1,0,1,1, 0},
    {1,1,0,0, 0,0,1,1, 1,1,0,0, 1,0,1,0, 0},
    {0,0,1,0, 1,1,0,1, 0,0,1,1, 1,1,0,0, 0},
    {1,0,0,1, 0,0,1,0, 0,1,0,0, 1,0,0,0, 0}
  };
  const char* chNames[4] = { "CH0 NOISE", "CH1 SQR", "CH2 SAW", "CH3 TRI" };
  const uint16_t chCols[4] = { TFT_MAGENTA, TFT_CYAN, TFT_YELLOW, TFT_GREEN };

  psg_type(0, OSC_NOISE);
  psg_type(1, OSC_SQUARE);
  psg_type(2, OSC_SAW);
  psg_type(3, OSC_TRI);
  psg_freq(1, 110.0f);
  psg_freq(2, 440.0f);
  psg_freq(3, 880.0f);

  tft.fillScreen(0x0842);
  tft.fillRect(0, 0, 240, 34, TFT_ORANGE);
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, TFT_ORANGE);
  tft.drawString("DEMO 2 : 4ch リズム", 120, 17);
  tft.setTextDatum(TL_DATUM);

  for (int j = 0; j < 4; j++) {
    tft.setFont(&fonts::Font2);
    tft.setTextColor(chCols[j], 0x0842);
    tft.setCursor(10, 52 + j * 42);
    tft.print(chNames[j]);
  }

  for (int repeat = 0; repeat < 4; repeat++) {
    for (int i = 0; i < 16; i++) {
      // ステップインジケータ更新
      for (int j = 0; j < 4; j++) {
        int sx = 86 + i * 9;
        int sy = 52 + j * 42;
        uint16_t c = pat[j][i] ? chCols[j] : 0x2104;
        tft.fillRect(sx, sy, 7, 16, c);
      }
      for (int t = 1; t < 5; t++) {
        for (int j = 0; j < 4; j++) {
          if (pat[j][i + 1]) {
            psg_vol(j, pat[j][i] * PSG_VOL_MAX);
          } else {
            psg_vol(j, (pat[j][i] * PSG_VOL_MAX) / t);
          }
        }
        delay(32);
      }
    }
  }
  psg_all_vol(0);
}

void runAllDemos() {
  demo1();
  demo2();
  showStage("PSG シンセ デモ完了", "PLAY FINISHED!", "Aボタンでもう一度再生", TFT_GREEN);
}

void setup() {
  pb.begin();
  psg_init();
  runAllDemos();
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_A)) {
    runAllDemos();
  }
  delay(20);
}
