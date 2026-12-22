/**************************************************************************
 * 24a_photo_slideshow for PicoBits（SDカード写真スライドショー基礎）
 *
 * SD カード内の /photos/（またはルート / および /Motion/）に保存された
 * JPEG 画像（*.jpg / *.jpeg）を自動スキャンし、フォトフレームのように
 * スライドショー表示するシンプルな入門サンプルです。
 *
 * ※ 音声（.wav）と同期してループ再生する版は
 *    次の「24b_audio_slideshow」をご覧ください。
 *
 * 操作:
 *   ・十字キー 右 / 左 ：次の写真 / 前の写真へ手動送り
 *   ・A ボタン         ：自動スライドショー ON / OFF（3.5秒間隔）
 *   ・B ボタン         ：下部のファイル名・ページ情報表示 ON / OFF
 *
 * Copyright (c) 2024 Kei KOMACHIYA (MIT License)
 **************************************************************************/
#include <PicoBits.h>
#include <JPEGDEC.h>

static constexpr int MAX_PHOTOS = 64;
static constexpr size_t DMA_PIXELS = 240 * 16;
static constexpr unsigned long SLIDE_INTERVAL_MS = 3500;

String photoPaths[MAX_PHOTOS];
int numPhotos = 0;
int curIdx = 0;
bool autoPlay = true;
bool showHud  = true;
unsigned long lastSlideMs = 0;

JPEGDEC jpeg;
FsFile myfile;
uint16_t dmaBuf[2][DMA_PIXELS];
uint8_t dmaSel = 0;

void* myOpen(const char* filename, int32_t* size) {
  myfile = pb.sd.open(filename, O_RDONLY);
  if (!myfile) return nullptr;
  *size = static_cast<int32_t>(myfile.size());
  return &myfile;
}
void myClose(void*) { if (myfile) myfile.close(); }
int32_t myRead(JPEGFILE*, uint8_t* buffer, int32_t length) {
  return myfile ? myfile.read(buffer, length) : 0;
}
int32_t mySeek(JPEGFILE*, int32_t position) {
  return (myfile && myfile.seekSet(position)) ? 1 : 0;
}

// RGB565 の 5-6-5 非対称量子化により暗部グレー RGB(4..7) が (R5=0,G6=1,B5=0)=純緑になる現象を空間ディザで補正
static inline void copyAndNeutralizeGray565BE(uint16_t* dst, const uint16_t* src,
                                              int x0, int y0, int w, int h) {
  for (int r = 0; r < h; r++) {
    const int y = y0 + r;
    const uint16_t* sRow = src + r * w;
    uint16_t* dRow = dst + r * w;
    for (int c = 0; c < w; c++) {
      uint16_t sw = sRow[c];
      if (sw == 0x2000 || sw == 0x4000) {
        dRow[c] = 0x0000;
      } else if ((sw & 0x2000) && sw != 0xFFFF) {
        uint16_t u = __builtin_bswap16(sw);
        uint16_t b5 = u & 0x1F;
        if ((u >> 11) == b5 && ((u >> 6) & 0x1F) == b5) {
          dRow[c] = (((x0 + c) ^ y) & 1) ? __builtin_bswap16(static_cast<uint16_t>(u + 0x0821))
                                          : static_cast<uint16_t>(sw & ~0x2000);
        } else {
          dRow[c] = sw;
        }
      } else {
        dRow[c] = sw;
      }
    }
  }
}

int JPEGDraw(JPEGDRAW* pDraw) {
  size_t pixels = (size_t)pDraw->iWidth * (size_t)pDraw->iHeight;
  if (pixels <= DMA_PIXELS) {
    copyAndNeutralizeGray565BE(dmaBuf[dmaSel], pDraw->pPixels, pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight);
    tft.pushImageDMA(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                     reinterpret_cast<const lgfx::swap565_t*>(dmaBuf[dmaSel]));
    dmaSel ^= 1;
  } else {
    tft.pushImage(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight,
                  reinterpret_cast<const lgfx::swap565_t*>(pDraw->pPixels));
  }
  return 1;
}

bool isJpegName(const char* name) {
  if (name[0] == '.') return false; // macOS の ._ ファイルを除外
  size_t len = strlen(name);
  if (len < 4) return false;
  auto endsWithCI = [&](const char* suffix) {
    size_t slen = strlen(suffix);
    if (len < slen) return false;
    const char* p = name + len - slen;
    for (size_t i = 0; i < slen; i++) {
      char a = p[i], b = suffix[i];
      if (a >= 'A' && a <= 'Z') a += 32;
      if (a != b) return false;
    }
    return true;
  };
  return endsWithCI(".jpg") || endsWithCI(".jpeg");
}

void scanFolder(const char* dirPath) {
  FsFile dir = pb.sd.open(dirPath);
  if (!dir || !dir.isDir()) return;
  FsFile entry;
  char name[96];
  while (entry.openNext(&dir, O_RDONLY) && numPhotos < MAX_PHOTOS) {
    if (!entry.isDir()) {
      entry.getName(name, sizeof(name));
      if (isJpegName(name)) {
        String prefix = (strcmp(dirPath, "/") == 0) ? "/" : String(dirPath) + "/";
        photoPaths[numPhotos++] = prefix + String(name);
      }
    }
    entry.close();
  }
  dir.close();
}

void scanPhotos() {
  numPhotos = 0;
  scanFolder("/photos");
  if (numPhotos == 0) scanFolder("/Photos");
  if (numPhotos == 0) scanFolder("/");
  if (numPhotos == 0) scanFolder("/Motion");

  // ファイル名昇順ソート
  for (int i = 0; i < numPhotos - 1; i++) {
    for (int j = i + 1; j < numPhotos; j++) {
      if (photoPaths[j] < photoPaths[i]) {
        String tmp = photoPaths[i];
        photoPaths[i] = photoPaths[j];
        photoPaths[j] = tmp;
      }
    }
  }
}

void showCurrentPhoto() {
  if (numPhotos <= 0) return;
  const char* path = photoPaths[curIdx].c_str();
  tft.fillScreen(TFT_BLACK);

  if (jpeg.open(path, myOpen, myClose, myRead, mySeek, JPEGDraw)) {
    jpeg.setPixelType(RGB565_BIG_ENDIAN);
    jpeg.setMaxOutputSize(DMA_PIXELS / 64);

    // 画像サイズに応じて中央配置（大きい場合は 1/2・1/4 縮小を自動選択）
    int scaleOpt = 0;
    int imgW = jpeg.getWidth(), imgH = jpeg.getHeight();
    if (imgW > 480 || imgH > 480) { scaleOpt = JPEG_SCALE_QUARTER; imgW /= 4; imgH /= 4; }
    else if (imgW > 240 || imgH > 240) { scaleOpt = JPEG_SCALE_HALF; imgW /= 2; imgH /= 2; }
    int ox = max(0, (240 - imgW) / 2);
    int oy = max(0, (240 - imgH) / 2);

    tft.startWrite();
    jpeg.decode(ox, oy, scaleOpt);
    tft.waitDMA();
    tft.endWrite();
    jpeg.close();
  }

  if (showHud) {
    tft.fillRect(0, 218, 240, 22, 0x0842);
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.setTextColor(TFT_WHITE, 0x0842);
    tft.setCursor(6, 223);
    String shortName = photoPaths[curIdx];
    int slash = shortName.lastIndexOf('/');
    if (slash >= 0) shortName = shortName.substring(slash + 1);
    if (shortName.length() > 16) shortName = shortName.substring(0, 15) + "~";
    tft.printf("%d/%d %s", curIdx + 1, numPhotos, shortName.c_str());

    tft.setTextColor(autoPlay ? TFT_GREEN : TFT_YELLOW, 0x0842);
    tft.setCursor(194, 223);
    tft.print(autoPlay ? "[AUTO]" : "[STOP]");
  }
  lastSlideMs = millis();
}

void setup() {
  Serial.begin(115200);
  pb.begin();
  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 12);
  tft.println("写真スライドショー");

  if (!pb.beginSD()) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.println("\nSDカードが見つかりません");
    while (true) delay(100);
  }

  scanPhotos();
  if (numPhotos == 0) {
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.println("\nJPEG (.jpg) ファイルが");
    tft.println("SDカードに見つかりません。");
    tft.setFont(&fonts::lgfxJapanGothic_12);
    tft.println("\n/photos/ またはルートに");
    tft.println("240x240 等の .jpg を");
    tft.println("保存してください。");
    while (true) delay(100);
  }
  showCurrentPhoto();
}

void loop() {
  pb.update();
  if (pb.wasPressed(PB_BTN_RIGHT) || pb.wasPressed(PB_BTN_DOWN)) {
    curIdx = (curIdx + 1) % numPhotos;
    showCurrentPhoto();
  } else if (pb.wasPressed(PB_BTN_LEFT) || pb.wasPressed(PB_BTN_UP)) {
    curIdx = (curIdx + numPhotos - 1) % numPhotos;
    showCurrentPhoto();
  } else if (pb.wasPressed(PB_BTN_A)) {
    autoPlay = !autoPlay;
    tone(PB_PIN_SPEAKER, autoPlay ? 880 : 440, 40);
    showCurrentPhoto();
  } else if (pb.wasPressed(PB_BTN_B)) {
    showHud = !showHud;
    showCurrentPhoto();
  }

  if (autoPlay && numPhotos > 1 && (millis() - lastSlideMs >= SLIDE_INTERVAL_MS)) {
    curIdx = (curIdx + 1) % numPhotos;
    showCurrentPhoto();
  }
  delay(20);
}
