# PicoBits

**PicoBits** は、Raspberry Pi Pico（RP2040 / RP2350）をベースにした、**240×240 IPS 液晶・スピーカー・ジョイスティック・A/B ボタン・環境光/温度センサ・microSD スロット**一体型の教育用メディアアート／ゲーム開発ボード＆オープンソース教材セットです。

美術大学の初年次〜2 年次プログラミング演習（クオーター 8 週）で、アンプラグド教材『P-Jump』から段階的にゲーム・オーディオビジュアル・30 fps 動画再生までを学べるように設計されています。

---

## 主な特徴

- **統合ライブラリ `PicoBits.h`**：通常版 Pico（SPI0）、4-bit SDIO 版（`v3_sdio`）、Pico 2（RP2350）を同一コードで自動判別
- **LovyanGFX + SPI1 連続 DMA + `clk_peri` 解放**：Arduino IDE のまま、標準 SPI 基板上で **240×240・30 fps 音声付き AVI 動画再生**を実現（250 MHz で最大 45.6 fps、限界検証 300 MHz では 2 Mbps 最高画質も 30.03 fps 完全同期）
- **RP2040 / RP2350 最適化済み `JPEGDEC` 同梱**：テーブル・主要処理の内蔵 SRAM 配置、RP2350（Cortex-M33）DSP SIMD 最適化、RGB565 暗部色転び・黒浮き補正を内蔵
- **公式マスコット＆日本語フォント標準内蔵**：外部フォントライブラリ不要で日本語表示が可能。`PicoBitsLogo.h`（公式ロゴ）と `Picosso.h`（ピコッソ／ピコダリ）を同梱
- **全 35 本の段階的カリキュラム**：プログラミング未経験者でもステップアップできる 6 ステージ構成

---

## 開発環境のセットアップ（Arduino IDE）

1. **ボードマネージャ**で `Raspberry Pi Pico/RP2040`（Earle Philhower 版 `arduino-pico` コア）をインストール
2. **ライブラリマネージャ**で以下をインストール：
   - `LovyanGFX`
   - `SdFat`
   - `Mozzi`（サウンド系サンプル `09`〜`12` で使用）
3. 本リポジトリの **`libraries/PicoBits/`** と **`libraries/JPEGDEC/`** の両方を Arduino の `libraries/` フォルダへコピー（`JPEGDEC` は RP2040/RP2350 最適化済みのため同梱版を使用してください）
4. Arduino IDE の推奨設定：
   - **Board**: `Raspberry Pi Pico`（または `Raspberry Pi Pico 2`）
   - **CPU Speed**: `250 MHz (Overclock)`（実用標準）
   - **Optimize**: `Optimize Even More (-O3)`
   - ※`25b_av_player_littlefs` のみ **Flash Size**: `2MB (Sketch: 1MB, FS: 1MB)`

---

## サンプルプログラム・学習ロードマップ（全 35 本）

### Stage 1：入出力・図形・変数・アニメーションの基礎
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `00_input_test` | A/B ボタン・5 方向ジョイスティック入力テスト（起動ガイド付き） |
| `00a_hello_draw` | **【超入門】** `setup()` のみ・約 15 行で円・四角・文字を描く |
| `00b_variable_animation` | **【超入門】** 変数 `x` と `dx` で円が左右に跳ね返るアニメーション |
| `00c_if_button` | **【超入門】** `if` 文と A/B ボタンで画面の色・文字を切り替える |
| `00d_for_pattern` | **【超入門】** `for` 文で縦ストライプ・市松格子・同心円を描く |
| `01_graphics_test` | 線・円・矩形・三角・メディアボタンなどの基本図形描画 |
| `02_bitmap_demo` | 公式 `PicoBITS` ロゴと『ピコッソ』4 コマ歩行アニメーション |
| `03_time_and_serial` | `millis()` による非ブロッキング時間制御とシリアルモニタ出力 |
| `04_move_and_draw` | **【入門橋渡し】** 変数・座標・`if` 文によるお絵かき＆壁跳ね返りボール |

### Stage 2：サウンド・シンセサイザー・オーディオビジュアル表現
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `05_pwm_sound_basic` | PWM デューティ比と音・液晶 RGB（緑チャンネル）・LED 調光の連動 |
| `06_pwm_sound_melody` | 配列によるオリジナル軽快マーチ演奏＋手書き風「ピコビッツ」画面 |
| `07_pwm_sound_phase` | 2 声の位相ズレが生む現代音楽的フェーズシフティング表現 |
| `08_pwm_psg_synth` | PWM 割り込み 4ch PSG シンセ（矩形/ノコギリ/三角/ノイズ＋液晶進行表示） |
| `09_sound_tables_arrays` | Mozzi バンブー波形テーブル演奏＋Core 1 音連動サークル描画 |
| `10_aa_fishing_cat` | 100% 文字・AA の釣りネコ＆泳ぐ魚（Mozzi 4 和音ピアノ＋インタラクティブ操作） |
| `11_bounce_sequencer` | 中心からのベクトル発射（距離＝速度）× 16 分音符拍子整列＋Pure Data 風マイクロサウンドのミニマル・バウンスシーケンサー |
| `12_fendoap_sequencer` | 8 トラック×16 ステップのドラムシーケンサー |

### Stage 3：センサとフィジカル・コンピューティング
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `13a_ambient_light_sensor` | 環境光・UV センサ（ALS-PT19: GP27）のリアルタイム計測 |
| `13b_temperature_sensor` | 温度センサ（MCP9700: GP26）＋ Pico 内蔵温度センサ計測 |
| `13c_sunny_charm` | **【センサ統合応用】** 光・UV と温度で表情が変わる 100% 文字・AA てるてる坊主（A で晴れを願う） |

### Stage 4：日本語テキスト・ナラティブ（ADV）表現
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `14_jp_font` | 内蔵日本語フォント基礎＋中谷宇吉郎『雪』（青空文庫・PD）ミニ読書 |
| `15_art_trial_adv` | 分岐型クラシック 3 分割 UI **『アート裁判』ADV**（プロローグ＋3 事件マルチエンド） |

### Stage 5：構造体・配列・本格ゲーム開発
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `16_particle_fireworks` | **【ゲーム入門橋渡し】** 構造体 `struct`＋配列で作る音と光の花火 |
| `17_jump_action` | 『ピコッソ』横スクロール・ジャンプアクション基礎 |
| `18_jump_action_bgm` | デュアルコア BGM 付きジャンプアクション完成版 |
| `19_simple_shooter` | 構造体と配列だけで約 180 行にまとめた入門カラーシューティング |
| `20_alien_shooter` | 効果音＋新タイトル画面＋横スクロール『ALIEN SHOOTER』決定版 |
| `21_slide_puzzle` | ラスコー洞窟壁画（Public Domain）を使った 4×4 スライドパズル（B 長押し見本） |
| `22_maze_chase` | 『ピコッソ』vs『ピコダリ』15×15 迷路ドットイートゲーム |
| `23_box_pusher` | 『ピコッソ』荷物運搬パズル（BFS 検証済み全 6 ステージ） |

### Stage 6：microSD 連携（写真・高音質 WAV・30 fps 同期動画）
| フォルダ | 学ぶこと・内容 |
| :--- | :--- |
| `24a_photo_slideshow` | SD カード内 `*.jpg` 自動スキャン写真スライドショー基礎（手動/自動切替） |
| `24b_audio_slideshow` | SD カード内の同名 `.jpg` ＋ `.wav` を 11-bit ΔΣ PWM 音声同期でループ再生するスライドショー |
| `25a_wav_player` | SD 直接ストリーミング WAV 音楽プレイヤー（22/44kHz 16-bit＋リアルタイム波形表示） |
| `25b_av_player_littlefs` | LittleFS 内蔵フラッシュ活用の 2 ファイル AV 再生（学習用） |
| `26_avi_parser` | 単一 AVI ファイル 30 fps 同期再生（自動 `*.avi` 検出・音量 OSD バー・FPS 計測） |

---

## microSD カードの準備（Stage 6 用）

本リポジトリには大容量のメディアファイルは含めていません。お手持ちの動画・画像を `ffmpeg` 等で変換し、microSD カード（FAT32）へ配置してください。

- **動画（`26_avi_parser` 用：ルート `/` に配置）**
  ```bash
  ffmpeg -i input.mp4 -vcodec mjpeg -pix_fmt yuvj420p -q:v 8 -r 30 \
    -vf "scale=240:240:force_original_aspect_ratio=increase,crop=240:240" \
    -acodec pcm_s16le -ar 8000 -ac 1 sample_240_30f_8k16b.avi
  ```
- **写真スライドショー（`24a` / `24b` 用：`/photos/` フォルダに配置）**
  - 240×240 の `01.jpg`, `02.jpg` ...（`24b` では同名の `01.wav`, `02.wav` ... を置くと音声同期再生になります）

実機ベンチマークの詳細は [`docs/fps_bench_log.md`](docs/fps_bench_log.md) をご覧ください。

---

## 制作支援ツール（`tools/`）

PicoBits 用の素材（スプライト RGB565・240×240 JPEG・動画 AVI・音声 WAV）を作成できる Processing ツールを同梱しています（詳細は [`tools/README.md`](tools/README.md)）：

- [`tools/picobits_converter/`](tools/picobits_converter/)：Processing 純粋スケッチ統合変換ツール（外部ライブラリ不要・公式ロゴ付き、動画/音声変換のみ `ffmpeg` 連携）

---

## ハードウェア・ライセンス

- 回路図・製造用ガーバーデータ・BOM・3D ケースデータ（STL）は [`hardware/`](hardware/) をご覧ください。
  - `hardware/v1_spi/`：通常版（SPI0）
  - `hardware/v3_sdio/`：SDIO 版（4-bit SDIO）
  - `hardware/case/`：3D プリントケース（`PicoBits_CASE.stl`）
  - `hardware/BOM.csv`：部品表（Lite 版 約 2,000 円 / Pro 版 約 2,500 円・部品相場の変動による）
- **ソフトウェア・ソースコード**：MIT License（詳細は [`LICENSE`](LICENSE) を参照）
- **ハードウェア設計・オリジナルグラフィック**：CC BY-SA 4.0
- **同梱ライブラリ**：改良版 `JPEGDEC`（Apache-2.0 / 上流 [bitbank2/JPEGDEC](https://github.com/bitbank2/JPEGDEC) ベース）
- **収録パブリックドメイン素材**：ラスコー洞窟壁画（Wikimedia Commons Public Domain）、中谷宇吉郎『雪』（青空文庫 Public Domain）
