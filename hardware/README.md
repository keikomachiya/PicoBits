# PicoBits Hardware

`PicoBits` のプリント基板（KiCad プロジェクト・回路図 PDF・製造用ガーバーデータ）、部品表（BOM）、および 3D プリント外装ケースデータです。

## 収録構成

```text
hardware/
├── v1_spi/                  # 通常版（SPI0 microSD + I2C0 拡張）
│   ├── PicoBits.kicad_pro / .kicad_sch / .kicad_pcb
│   ├── PicoBits_v1_schematic.pdf
│   ├── PicoBits_v1_pcb.pdf
│   ├── PicoBits_v1_gerber.zip
│   ├── PicoBits-3DF.png / PicoBits-3DB.png
│   └── logo.kicad_mod / logo_14.kicad_mod / satugei.kicad_mod
├── v3_sdio/                 # SDIO版（4-bit SDIO microSD）
│   ├── Picobits_v3.kicad_pro / .kicad_sch / .kicad_pcb
│   ├── PicoBits_v3_schematic.pdf
│   ├── PicoBits_v3_gerber.zip
│   ├── Picobits_v3.png / Picobits_pro.png
│   └── logo.kicad_mod / logo_14.kicad_mod / satugei.kicad_mod
├── case/                    # 外装ケース 3D データ
│   ├── PicoBits_CASE.stl
│   └── PicoBits_CASE_preview.png
├── BOM.csv                  # 部品表（Lite版 / Pro版 共通）
└── README.md
```

## 基板バリエーション

### 1) 通信方式：`v1_spi` と `v3_sdio`
- **`v1_spi/`（通常版・SPI0）**：microSD をハードウェア SPI0 で接続（250 MHz 時生読込 **3.89 MB/s**）。空きピン GP20/GP21 は I2C0 拡張端子として利用可能です。
- **`v3_sdio/`（SDIO 版・4-bit SDIO）**：microSD を PIO 駆動の 4-bit SDIO で接続（250 MHz 時生読込 **16.42〜17.04 MB/s**）。高画質動画再生や高速読込に有利です。
- 統合ライブラリ `PicoBits.h` が起動時に SPI0 / 4-bit SDIO を自動判別するため、**同一スケッチがそのまま両基板で動作**します。また Raspberry Pi Pico（RP2040）と Pico 2（RP2350）のどちらにも対応しています。

### 2) 実装構成：Lite 版 と Pro 版（教材費目安）
- **Lite 版（約 2,000 円）**：USB 給電のみ・microSD なし（基礎プログラミング、ゲーム制作、電子楽器向け）
- **Pro 版（約 2,500 円・部品相場の変動による）**：microSD スロット＋LiPo 充電回路（LTC4054）＋バッテリー＋温度・光センサ追加（動画再生、静止画スライドショー、自律駆動作品向け）

## ガーバーデータ発注目安
`v1_spi/PicoBits_v1_gerber.zip` または `v3_sdio/PicoBits_v3_gerber.zip` をそのまま基板製造サービス（JLCPCB / PCBWay 等）へアップロードできます。

- 層数：**2 層**
- 板厚：**1.6 mm**
- 表面処理：HASL（Lead-Free 推奨）
- レジスト色：お好み（教材標準は黒）

## ケース 3D プリント
`case/PicoBits_CASE.stl` を一般的な FDM 3D プリンタ（PLA / PETG、積層 0.2 mm 目安）で出力し、M3×10 mm 皿頭タッピングねじ 3 本で固定します。完成形ではなく、粘土・木彫・塗装などで加工するための「骨格」としても活用できます。

## ピンアサイン（RP2040 / RP2350 共通）

| GPIO | 機能 |
| :---: | :--- |
| GP0, GP1 | UART0 (TX, RX) |
| GP2 | PWM オーディオ出力（13mm スピーカー / 3.5mm ジャック） |
| GP3〜GP7 | 5 方向ジョイスティック（Center, UP, RIGHT, LEFT, DOWN） |
| GP8〜GP13 | ST7789 240×240 TFT LCD（DC, CS, SCK, MOSI, RST, BL） |
| GP14, GP15 | A / B タクトスイッチ |
| GP16〜GP19 | microSD（通常版：SPI0 / SDIO 版：DAT0〜DAT3） |
| GP20, GP21 | 通常版：I2C0 / SDIO 版：CMD, CLK |
| GP26, GP27, GP28 | 温度センサ MCP9700、光センサ ALS-PT19、拡張 ADC2 |
