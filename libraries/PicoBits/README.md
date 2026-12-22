# PicoBits Library (v2.0)

Raspberry Pi Pico（RP2040）/ Pico 2（RP2350）および PicoBits 基板（旧 SPI 版 / 4-bit SDIO 版）を **1つのコード・設定変更なし** で扱うための統合ライブラリです。

## 特長

- **LovyanGFX ベース**：`User_Setup.h` の編集が一切不要。ライブラリマネージャで更新しても設定が壊れません。
- **ハードウェア SPI1 ＋ DMA**：LCD 制御に PIO を消費しないため、PIO を SDIO 等に丸ごと空けられます。
- **日本語フォント標準内蔵**：`misakiUTF16` 不要。`tft.setFont(&fonts::lgfxJapanGothic_16)` 等ですぐに日本語描画可能。
- **SD カード自動判別（4-bit SDIO / SPI0）**：起動時に 4-bit SDIO（`CLK=21, CMD=20, DAT0..3=16..19`）を試し、旧基板なら自動で SPI0（`RX=16, CS=17, SCK=18, TX=19`）にフォールバックします。
- **DMA ダブルバッファ AVI プレイヤー**：`PicoBitsAVI` により 240×240 MJPEG＋PCM 音声再生とリアルタイム FPS / SD読込時間計測に対応。

## 必要なライブラリ（Arduino IDE ライブラリマネージャ）

1. **LovyanGFX**（v1.2 以降推奨、Pico 2 対応）
2. **JPEGDEC**（動画再生 `PicoBitsAVI` を使う場合のみ）
3. ボードマネージャ：**Raspberry Pi Pico/RP2040/RP2350**（Earle Philhower 版 `arduino-pico`、`SdFat` 同梱）

## 最小コード例

```cpp
#include <PicoBits.h>

void setup() {
  pb.begin();
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.println("こんにちは PicoBits!");
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_A)) {
    tft.fillScreen(TFT_NAVY);
    tft.println("Aボタンが押されました");
  }
}
```
