/**
 * picobits_converter.pde
 * PicoBits 統合メディア変換ツール（Processing 標準機能のみ / 外部ライブラリ不要）
 *
 * 機能:
 *   1. スプライト変換（Splite.h 互換 RGB565 C配列）
 *      - 16x16 / 24x24 / 32x32、透過 -> 0x0000、左右反転ペア (_l / _r) 対応
 *   2. スライドショー JPEG 変換（240x240）
 *      - 単一画像またはフォルダ一括連番 (01.jpg, 02.jpg ...)、Crop / Fit 切替
 *   3. 動画（AVI）・音声（WAV）変換（ffmpeg 連携）
 *      - AVI: 240x240 / 30fps / MJPEG (-q:v 8/4/2) / 8kHz 16-bit mono PCM
 *      - WAV: 22050Hz / 44100Hz 16-bit mono PCM（メタデータ削除）
 *
 * 使い方:
 *   Processing IDE でこのファイルを開き、「実行（▶）」ボタンを押してください。
 *   変換後のファイルはスケッチ内の picobits_converted/ フォルダに保存されます。
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 */

import java.awt.Desktop;
import java.io.BufferedReader;
import java.io.File;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.Arrays;

// 設定状態
int spriteSize = 16;          // 16 / 24 / 32
boolean makeFlipPair = true;  // _l / _r ペア生成
boolean cropMode = true;      // true: 中央トリミング, false: 黒帯全体表示
int aviQuality = 8;           // 8 (標準) / 4 (高画質) / 2 (最高画質)
int wavRate = 22050;          // 22050 / 44100

// 内部状態
String ffmpegPath = "";
String outDirPath = "";
PImage logoImg = null;
PImage previewImg = null;
int previewW = 0;
int previewH = 0;
boolean previewIsPixelArt = false;
String previewLabel = "ここに変換結果のプレビューが表示されます";

// カラーテーマ（ホワイト + レモンイエロー）
final color COL_BG            = color(250, 250, 250);
final color COL_CARD          = color(255, 255, 255);
final color COL_BORDER        = color(226, 226, 220);
final color COL_LEMON         = color(250, 238, 55);
final color COL_LEMON_HOVER   = color(255, 252, 205);
final color COL_LEMON_BORDER  = color(220, 205, 25);
final color COL_INK           = color(24, 24, 24);
final color COL_MUTED         = color(105, 105, 100);
final color COL_DISABLED_BG   = color(238, 238, 234);
final color COL_DISABLED_TXT  = color(155, 155, 150);

volatile boolean isBusy = false;
ArrayList<String> logLines = new ArrayList<String>();
ArrayList<Btn> buttons = new ArrayList<Btn>();
PFont uiFont;

class Btn {
  float x, y, w, h;
  String label;
  int id;
  boolean selected;

  Btn(int id, float x, float y, float w, float h, String label) {
    this.id = id;
    this.x = x;
    this.y = y;
    this.w = w;
    this.h = h;
    this.label = label;
    this.selected = false;
  }

  boolean hit(float mx, float my) {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
  }

  void display(boolean active, boolean disabled) {
    stroke(active ? COL_LEMON_BORDER : COL_BORDER);
    strokeWeight(1.5);
    if (disabled) {
      fill(COL_DISABLED_BG);
    } else if (active) {
      fill(COL_LEMON);
    } else if (hit(mouseX, mouseY)) {
      fill(COL_LEMON_HOVER);
    } else {
      fill(COL_CARD);
    }
    rect(x, y, w, h, 6);

    fill(disabled ? COL_DISABLED_TXT : COL_INK);
    textAlign(CENTER, CENTER);
    textSize(12);
    text(label, x + w / 2, y + h / 2 - 1);
  }
}

void setup() {
  size(760, 556);
  surface.setTitle("PicoBits メディア変換ツール (Processing)");
  uiFont = createFont("SansSerif", 14, true);
  textFont(uiFont);

  logoImg = loadImage("picobits_logo.png");

  outDirPath = sketchPath("picobits_converted");
  File outDir = new File(outDirPath);
  if (!outDir.exists()) {
    outDir.mkdirs();
  }

  ffmpegPath = findFfmpeg();
  addLog("起動完了。出力先: " + outDirPath);
  if (ffmpegPath.length() > 0) {
    addLog("ffmpeg を検出: " + ffmpegPath);
  } else {
    addLog("注意: ffmpeg が未検出です（画像変換はそのまま使えます）。");
  }

  buildButtons();
}

void buildButtons() {
  buttons.clear();
  // セクション 1: スプライト変換
  buttons.add(new Btn(10, 24,  112, 62, 28, "16x16"));
  buttons.add(new Btn(11, 92,  112, 62, 28, "24x24"));
  buttons.add(new Btn(12, 160, 112, 62, 28, "32x32"));
  buttons.add(new Btn(13, 232, 112, 134, 28, "_l/_r 反転ペア: ON"));
  buttons.add(new Btn(14, 24,  148, 342, 32, "画像を選んで Splite.h を生成"));

  // セクション 2: スライドショー JPEG
  buttons.add(new Btn(20, 24,  228, 168, 28, "中央トリミング (Crop)"));
  buttons.add(new Btn(21, 198, 228, 168, 28, "黒帯全体表示 (Fit)"));
  buttons.add(new Btn(22, 24,  264, 168, 32, "画像 1 枚を 240x240"));
  buttons.add(new Btn(23, 198, 264, 168, 32, "フォルダ一括 01.jpg.."));

  // セクション 3: 動画 / 音声 (ffmpeg)
  buttons.add(new Btn(30, 24,  344, 98, 28, "画質 標準(8)"));
  buttons.add(new Btn(31, 128, 344, 98, 28, "画質 高(4)"));
  buttons.add(new Btn(32, 232, 344, 134, 28, "画質 最高(2)"));
  buttons.add(new Btn(33, 24,  378, 168, 28, "WAV: 22050 Hz"));
  buttons.add(new Btn(34, 198, 378, 168, 28, "WAV: 44100 Hz"));
  buttons.add(new Btn(35, 24,  412, 342, 32, "動画 / 音声を選んで AVI / WAV 変換"));

  // 出力フォルダを開く
  buttons.add(new Btn(90, 566, 412, 170, 32, "出力フォルダを開く"));
}

void draw() {
  background(COL_BG);

  // ヘッダ（ホワイト + 下部レモンイエローライン）
  noStroke();
  fill(COL_CARD);
  rect(0, 0, width, 64);
  fill(COL_LEMON);
  rect(0, 64, width, 4);

  if (logoImg != null) {
    image(logoImg, 18, 7, 94, 54);
  }
  fill(COL_INK);
  textAlign(LEFT, CENTER);
  textSize(17);
  text("メディア変換ツール", 124, 26);
  fill(COL_MUTED);
  textSize(11);
  text("Processing 純粋スケッチ / RGB565・JPEG 240x240・ffmpeg 連携", 124, 46);

  // セクション見出しカード
  drawSectionCard(14, 82, 362, 108, "1. スプライト変換（Splite.h / RGB565）");
  drawSectionCard(14, 198, 362, 108, "2. スライドショー JPEG 変換（240x240）");
  drawSectionCard(14, 314, 362, 140, "3. 動画（AVI）・音声（WAV）変換（ffmpeg）");

  // プレビューパネル
  drawSectionCard(390, 82, 356, 318, "プレビュー");
  fill(244, 244, 240);
  stroke(COL_BORDER);
  strokeWeight(1);
  rect(448, 118, 240, 240);
  if (previewImg != null) {
    if (previewIsPixelArt) {
      noSmooth();
      image(previewImg, 448, 118, 240, 240);
      smooth();
    } else {
      image(previewImg, 448, 118, 240, 240);
    }
  } else {
    fill(COL_MUTED);
    textAlign(CENTER, CENTER);
    textSize(12);
    text("NO PREVIEW", 568, 238);
  }
  fill(COL_MUTED);
  textAlign(CENTER, CENTER);
  textSize(11);
  text(previewLabel, 568, 379);

  // ボタン描画
  for (int i = 0; i < buttons.size(); i++) {
    Btn b = buttons.get(i);
    boolean active = false;
    boolean disabled = isBusy && b.id != 90;
    if (b.id == 10) active = (spriteSize == 16);
    if (b.id == 11) active = (spriteSize == 24);
    if (b.id == 12) active = (spriteSize == 32);
    if (b.id == 13) {
      b.label = makeFlipPair ? "_l/_r 反転ペア: ON" : "_l/_r 反転ペア: OFF";
      active = makeFlipPair;
    }
    if (b.id == 20) active = cropMode;
    if (b.id == 21) active = !cropMode;
    if (b.id == 30) active = (aviQuality == 8);
    if (b.id == 31) active = (aviQuality == 4);
    if (b.id == 32) active = (aviQuality == 2);
    if (b.id == 33) active = (wavRate == 22050);
    if (b.id == 34) active = (wavRate == 44100);
    if (b.id == 14 || b.id == 22 || b.id == 23 || b.id == 35) active = true;
    b.display(active, disabled);
  }

  // ログパネル（ライトテーマ）
  fill(COL_CARD);
  stroke(COL_BORDER);
  strokeWeight(1);
  rect(14, 464, 732, 78, 6);
  fill(COL_LEMON);
  noStroke();
  rect(14, 464, 4, 78, 2);
  fill(COL_INK);
  textAlign(LEFT, TOP);
  textSize(11);
  synchronized (logLines) {
    int maxShow = 4;
    int start = max(0, logLines.size() - maxShow);
    float ly = 472;
    for (int i = start; i < logLines.size(); i++) {
      text(logLines.get(i), 26, ly);
      ly += 16;
    }
  }
}

void drawSectionCard(float x, float y, float w, float h, String title) {
  fill(COL_CARD);
  stroke(COL_BORDER);
  strokeWeight(1);
  rect(x, y, w, h, 8);
  noStroke();
  fill(COL_LEMON);
  rect(x + 12, y + 9, 4, 14, 2);
  fill(COL_INK);
  textAlign(LEFT, CENTER);
  textSize(12);
  text(title, x + 22, y + 16);
}

void mousePressed() {
  for (int i = 0; i < buttons.size(); i++) {
    Btn b = buttons.get(i);
    if (!b.hit(mouseX, mouseY)) continue;

    if (isBusy && b.id != 90) return;

    switch (b.id) {
      case 10: spriteSize = 16; break;
      case 11: spriteSize = 24; break;
      case 12: spriteSize = 32; break;
      case 13: makeFlipPair = !makeFlipPair; break;
      case 14: selectInput("スプライト画像（PNG/JPG/GIF）を選択", "onSpriteSelected"); break;

      case 20: cropMode = true; break;
      case 21: cropMode = false; break;
      case 22: selectInput("240x240 JPEG に変換する画像を選択", "onSlideFileSelected"); break;
      case 23: selectFolder("一括変換する画像フォルダを選択", "onSlideFolderSelected"); break;

      case 30: aviQuality = 8; break;
      case 31: aviQuality = 4; break;
      case 32: aviQuality = 2; break;
      case 33: wavRate = 22050; break;
      case 34: wavRate = 44100; break;
      case 35: selectInput("変換する動画または音声ファイルを選択", "onMediaSelected"); break;

      case 90: openOutputFolder(); break;
    }
    break;
  }
}

// ===== 1. スプライト変換 (RGB565 Splite.h) =====
void onSpriteSelected(File selection) {
  if (selection == null) return;
  PImage src = loadImage(selection.getAbsolutePath());
  if (src == null) {
    addLog("エラー: 画像を読み込めませんでした: " + selection.getName());
    return;
  }

  int w = spriteSize;
  int h = spriteSize;
  String name = sanitizeName(selection.getName());
  src.loadPixels();

  int[] px565 = new int[w * h];
  PImage prev = createImage(w, h, ARGB);
  prev.loadPixels();

  // 最近傍リサイズ & RGB888 -> RGB565 変換
  for (int y = 0; y < h; y++) {
    int sy = (int)((long)y * src.height / h);
    for (int x = 0; x < w; x++) {
      int sx = (int)((long)x * src.width / w);
      int c = src.pixels[sy * src.width + sx];
      int a = (c >> 24) & 0xFF;
      int r = (c >> 16) & 0xFF;
      int g = (c >> 8)  & 0xFF;
      int b = c & 0xFF;
      if (a < 128) {
        px565[y * w + x] = 0x0000;
        prev.pixels[y * w + x] = color(0, 0, 0, 255);
      } else {
        int v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        px565[y * w + x] = v;
        int rr = ((v >> 11) & 0x1F) * 255 / 31;
        int gg = ((v >> 5)  & 0x3F) * 255 / 63;
        int bb = (v & 0x1F) * 255 / 31;
        prev.pixels[y * w + x] = color(rr, gg, bb, 255);
      }
    }
  }
  prev.updatePixels();

  ArrayList<String> lines = new ArrayList<String>();
  lines.add("#ifndef Splite_h");
  lines.add("#define Splite_h");
  lines.add("#include <Arduino.h>");
  lines.add("");

  if (makeFlipPair) {
    int[] flipped = new int[w * h];
    for (int y = 0; y < h; y++) {
      for (int x = 0; x < w; x++) {
        flipped[y * w + (w - 1 - x)] = px565[y * w + x];
      }
    }
    appendArray(lines, name + "_l", w, h, flipped);
    lines.add("");
    appendArray(lines, name + "_r", w, h, px565);
  } else {
    appendArray(lines, name, w, h, px565);
  }
  lines.add("");
  lines.add("#endif // Splite_h");

  String outPath = outDirPath + File.separator + name + "_Splite.h";
  saveStrings(outPath, lines.toArray(new String[0]));

  previewImg = prev;
  previewW = w;
  previewH = h;
  previewIsPixelArt = true;
  previewLabel = name + " (" + w + "x" + h + " RGB565)";
  addLog("スプライト出力完了: " + outPath);
}

void appendArray(ArrayList<String> lines, String name, int w, int h, int[] px) {
  lines.add("// Image Size: " + w + "x" + h + " pixels");
  lines.add("const unsigned short " + name + "[" + (w * h) + "] PROGMEM = {");
  for (int y = 0; y < h; y++) {
    StringBuilder sb = new StringBuilder("  ");
    for (int x = 0; x < w; x++) {
      sb.append("0x").append(hex(px[y * w + x], 4)).append(", ");
    }
    lines.add(sb.toString());
  }
  lines.add("};");
}

// ===== 2. スライドショー JPEG 変換 (240x240) =====
void onSlideFileSelected(File selection) {
  if (selection == null) return;
  File photosDir = new File(outDirPath, "photos");
  if (!photosDir.exists()) photosDir.mkdirs();
  String stem = stripExtension(selection.getName());
  File dst = new File(photosDir, stem + ".jpg");
  if (convertOneJpeg(selection, dst)) {
    addLog("JPEG 変換完了: " + dst.getAbsolutePath());
  }
}

void onSlideFolderSelected(File folder) {
  if (folder == null || !folder.isDirectory()) return;
  File[] files = folder.listFiles();
  if (files == null || files.length == 0) {
    addLog("フォルダ内に画像がありませんでした。");
    return;
  }
  Arrays.sort(files);
  File photosDir = new File(outDirPath, "photos");
  if (!photosDir.exists()) photosDir.mkdirs();

  int idx = 1;
  for (int i = 0; i < files.length; i++) {
    File f = files[i];
    if (!f.isFile()) continue;
    String ext = fileExtension(f.getName());
    if (ext.equals("png") || ext.equals("jpg") || ext.equals("jpeg") || ext.equals("gif")) {
      String outName = nf(idx, 2) + ".jpg";
      File dst = new File(photosDir, outName);
      if (convertOneJpeg(f, dst)) {
        idx++;
      }
    }
  }
  addLog("一括 JPEG 変換完了: " + (idx - 1) + " 枚 -> " + photosDir.getAbsolutePath());
}

boolean convertOneJpeg(File srcFile, File dstFile) {
  PImage src = loadImage(srcFile.getAbsolutePath());
  if (src == null) {
    addLog("スキップ（読込失敗）: " + srcFile.getName());
    return false;
  }
  PGraphics pg = createGraphics(240, 240);
  pg.beginDraw();
  pg.background(0);
  float scale;
  if (cropMode) {
    scale = max(240.0 / src.width, 240.0 / src.height);
  } else {
    scale = min(240.0 / src.width, 240.0 / src.height);
  }
  float dw = src.width * scale;
  float dh = src.height * scale;
  pg.imageMode(CENTER);
  pg.image(src, 120, 120, dw, dh);
  pg.endDraw();
  pg.save(dstFile.getAbsolutePath());

  previewImg = pg.get();
  previewIsPixelArt = false;
  previewLabel = dstFile.getName() + " (240x240 JPEG)";
  return true;
}

// ===== 3. 動画 / 音声変換 (ffmpeg ProcessBuilder) =====
void onMediaSelected(final File selection) {
  if (selection == null) return;
  if (ffmpegPath.length() == 0) {
    addLog("エラー: ffmpeg が見つかりません（brew install ffmpeg 等）。");
    return;
  }
  final String ext = fileExtension(selection.getName());
  final boolean isVideo = ext.equals("mp4") || ext.equals("mov") || ext.equals("mkv")
                       || ext.equals("webm") || ext.equals("avi") || ext.equals("m4v");
  final boolean isAudio = ext.equals("mp3") || ext.equals("flac") || ext.equals("m4a")
                       || ext.equals("wav") || ext.equals("ogg") || ext.equals("aiff") || ext.equals("aif");

  if (!isVideo && !isAudio) {
    addLog("未対応の拡張子です: " + selection.getName());
    return;
  }

  final int qv = aviQuality;
  final boolean useCrop = cropMode;
  final int ar = wavRate;
  isBusy = true;

  Thread worker = new Thread(new Runnable() {
    public void run() {
      try {
        String stem = stripExtension(selection.getName());
        ArrayList<String> cmd = new ArrayList<String>();
        File dst;

        if (isVideo) {
          dst = new File(outDirPath, stem + "_240_30f_8k16b.avi");
          String vf = useCrop
            ? "scale=240:240:force_original_aspect_ratio=increase,crop=240:240"
            : "scale=240:240:force_original_aspect_ratio=decrease,pad=240:240:(ow-iw)/2:(oh-ih)/2:black";
          cmd.add(ffmpegPath);
          cmd.add("-y");
          cmd.add("-i"); cmd.add(selection.getAbsolutePath());
          cmd.add("-vcodec"); cmd.add("mjpeg");
          cmd.add("-pix_fmt"); cmd.add("yuvj420p");
          cmd.add("-q:v"); cmd.add(str(qv));
          cmd.add("-r"); cmd.add("30");
          cmd.add("-vf"); cmd.add(vf);
          cmd.add("-acodec"); cmd.add("pcm_s16le");
          cmd.add("-ar"); cmd.add("8000");
          cmd.add("-ac"); cmd.add("1");
          cmd.add(dst.getAbsolutePath());
          addLog("動画変換開始: " + selection.getName() + " (-q:v " + qv + ")");
        } else {
          dst = new File(outDirPath, stem + ".wav");
          cmd.add(ffmpegPath);
          cmd.add("-y");
          cmd.add("-i"); cmd.add(selection.getAbsolutePath());
          cmd.add("-ac"); cmd.add("1");
          cmd.add("-ar"); cmd.add(str(ar));
          cmd.add("-acodec"); cmd.add("pcm_s16le");
          cmd.add("-map_metadata"); cmd.add("-1");
          cmd.add(dst.getAbsolutePath());
          addLog("音声変換開始: " + selection.getName() + " (" + ar + " Hz)");
        }

        ProcessBuilder pb = new ProcessBuilder(cmd);
        pb.redirectErrorStream(true);
        Process proc = pb.start();
        BufferedReader br = new BufferedReader(new InputStreamReader(proc.getInputStream()));
        String line;
        while ((line = br.readLine()) != null) {
          if (line.indexOf("time=") >= 0 || line.indexOf("Error") >= 0) {
            addLog("ffmpeg: " + line.trim());
          }
        }
        int code = proc.waitFor();
        if (code == 0) {
          addLog("変換完了: " + dst.getAbsolutePath());
        } else {
          addLog("変換失敗 (exit=" + code + ")");
        }
      } catch (Exception ex) {
        addLog("例外エラー: " + ex.getMessage());
      } finally {
        isBusy = false;
      }
    }
  });
  worker.start();
}

// ===== ユーティリティ =====
String findFfmpeg() {
  String[] cands = {
    "/opt/homebrew/bin/ffmpeg",
    "/usr/local/bin/ffmpeg",
    "/usr/bin/ffmpeg",
    "C:\\ffmpeg\\bin\\ffmpeg.exe"
  };
  for (int i = 0; i < cands.length; i++) {
    File f = new File(cands[i]);
    if (f.exists() && f.canExecute()) {
      return f.getAbsolutePath();
    }
  }
  try {
    Process p = new ProcessBuilder("ffmpeg", "-version").start();
    if (p.waitFor() == 0) return "ffmpeg";
  } catch (Exception ignored) {}
  return "";
}

void openOutputFolder() {
  try {
    File d = new File(outDirPath);
    if (!d.exists()) d.mkdirs();
    if (Desktop.isDesktopSupported()) {
      Desktop.getDesktop().open(d);
    }
  } catch (Exception ex) {
    addLog("フォルダを開けませんでした: " + ex.getMessage());
  }
}

void addLog(String msg) {
  synchronized (logLines) {
    logLines.add(msg);
    if (logLines.size() > 80) {
      logLines.remove(0);
    }
  }
  println(msg);
}

String fileExtension(String filename) {
  int dot = filename.lastIndexOf('.');
  if (dot < 0 || dot == filename.length() - 1) return "";
  return filename.substring(dot + 1).toLowerCase();
}

String stripExtension(String filename) {
  int dot = filename.lastIndexOf('.');
  return (dot > 0) ? filename.substring(0, dot) : filename;
}

String sanitizeName(String filename) {
  String s = stripExtension(filename).replaceAll("[^a-zA-Z0-9_]", "_");
  if (s.length() == 0 || Character.isDigit(s.charAt(0))) {
    s = "spr_" + s;
  }
  return s;
}
