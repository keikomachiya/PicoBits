# PicoBits 制作支援ツール（`tools/`）

PicoBits 用の画像・スプライト・動画・音声素材をまとめて作成できる **Processing 統合変換ツール** を同梱しています。

---

## Processing 統合変換スケッチ（`picobits_converter/`）

- **動作環境**：Processing 3 / 4（外部ライブラリ不要）
  - 画像変換（スプライト / スライドショー JPEG）は Processing 単体で動作します。
  - 動画（AVI）・音声（WAV）変換のみ `ffmpeg` が必要です（macOS: `brew install ffmpeg` ／ Windows: `winget install Gyan.FFmpeg`）。
- **使い方**：
  1. Processing IDE で `picobits_converter/picobits_converter.pde` を開きます。
  2. 実行ボタン（▶）を押します。
  3. 変換後のファイルは `picobits_converter/picobits_converted/` フォルダへ保存されます。

### 機能一覧
1. **スプライト変換（`Splite.h` / RGB565）**
   - `16×16` / `24×24` / `32×32`、透過 → `0x0000`、`_l` / `_r` 左右反転ペア生成に対応。
2. **スライドショー JPEG 変換（240×240）**
   - 画像 1 枚またはフォルダ一括連番（`01.jpg`, `02.jpg`, ...）、中央トリミング（Crop）/ 黒帯全体表示（Fit）切替に対応。
3. **動画（AVI）・音声（WAV）変換（`ffmpeg` 連携）**
   - **動画（`26_avi_parser` 用）**：`240×240` / `30 fps` / MJPEG（`-q:v 8 / 4 / 2`）/ `8 kHz 16-bit mono PCM` → `*_240_30f_8k16b.avi`
   - **音声（`25a_wav_player` / `24b_audio_slideshow` 用）**：`22050 / 44100 Hz 16-bit mono PCM`（メタデータ削除） → `*.wav`
