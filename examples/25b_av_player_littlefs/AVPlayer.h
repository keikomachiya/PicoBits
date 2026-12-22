/* Pico Audio and Video Player
 * by: Kei Komachiya
 * date: June 12rd, 2024
 * license: Creative Commons - Attribution - Non-Commercial.  More information available at: http://creativecommons.org/licenses/by-nc/3.0/
 * links: Project Episode Link: (removed) 
 * note: This code was forked from Open Source Mini Video Player Code by Alex　(open-source MJPEG demo)
 * Plays Motion JPEG files (30fps) and PCM audio (8bit/8k) within 1 min.
 */
/*
 * require libraries:
 * https://github.com/Bodmer/TFT_eSPI
 * https://github.com/greiman/SdFat
 * https://github.com/bitbank2/JPEGDEC.git
 */
#ifndef _AVPLAYER_H_
#define _AVPLAYER_H_

#define READ_BUFFER_SIZE 1024
#define MAXOUTPUTSIZE (MAX_BUFFERED_PIXELS / 16 / 16)

#include <PicoBits.h>
/* JPEG */
#include <JPEGDEC.h>
  JPEGDEC jpegDec;
#include <LittleFS.h>
#include "sdios.h"
#include "FreeStack.h"
#include "pico/stdlib.h"
#include "hardware/pwm.h"

uint8_t *_mjpeg_buf;

// Set PRE_ALLOCATE true to pre-allocate file clusters.
const bool PRE_ALLOCATE = true;

class AVPlayer
{
public:

  bool setTFT(int rotation, int txtSize) {
    pb.begin(rotation, 255);
    tft.setTextSize(txtSize);
    return true;
  }

  bool setPWM(int sps, int speakerPin, float pwmFreq, int pwmRange) {
    gpio_set_function(speakerPin, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(speakerPin);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, pwmFreq);
    pwm_config_set_wrap(&config, pwmRange);
    pwm_init(slice_num, &config, true);
    pwm_set_enabled(slice_num, true);
    return true;
  }

  bool setSD_FS() {
    if (!pb.beginSD()) {
      Serial.println("SD initialization failed!");
      return false;
    }
    Serial.printf("SD mounted: %s (%.1f MHz)\n", pb.sdModeName(), pb.storage.clockMHz());
    delay(200);

    // LittleFS初期化
    if (!LittleFS.begin()) {
      Serial.println("Failed to initialize LittleFS");
      return false;
    }
    delay(200);

    return true;
  }

  bool copySD2FS(const char* soundFile) {
    aFile = pb.sd.open(soundFile, O_RDONLY);
    if (!aFile) {
      Serial.println("Failed to open WAV file!");
      return false;
    }
  
    // ファイルサイズを取得
    fileSize = aFile.size();
    // ファイルをフラッシュメモリにコピー
    fsFile = LittleFS.open(soundFile, "w");
    if (!fsFile) {
      Serial.println("Failed to open LittleFS file for writing");
      aFile.close();
      return false;
    }
    //ロードプロセス
    uint32_t i;
    uint8_t buffer[64];
    size_t bytesRead;
    while ((bytesRead = aFile.read(buffer, sizeof(buffer))) > 0) {
      fsFile.write(buffer, bytesRead);
      tft.setCursor(20, 120);
      int32_t loading_w = map(i*64,0,fileSize,0,196);
      tft.drawRect(20, 116, 200, 8, 0xFFFF);
      tft.fillRect(22, 118, loading_w, 4, 0xFFFF);
      tft.setCursor(20, 100);
      tft.printf("Loading.. %d / %d bytes",i*64,fileSize);
      i++;
    }
    tft.fillScreen(TFT_BLACK);  //背景の塗りつぶし
    fsFile.close();
    aFile.close();
      delay(1000);
    return true;
  }

// pixel drawing callback
static int JPEGDraw(JPEGDRAW* pDraw) {
#ifdef USE_DMA
  // Double buffering is used, the bitmap is copied to the buffer by pushImageDMA() the
  // bitmap can then be updated by the jpeg decoder while DMA is in progress
  if (dmaBufferSel) dmaBufferPtr = dmaBuffer2;
  else dmaBufferPtr = dmaBuffer1;
  dmaBufferSel = !dmaBufferSel;  // Toggle buffer selection
  //  pushImageDMA() will clip the image block at screen boundaries before initiating DMA
  tft.pushImageDMA(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight, pDraw->pPixels, dmaBufferPtr);  // Initiate DMA - blocking only if last DMA is not complete
  // The DMA transfer of image block to the TFT is now in progress...
#else
  // Non-DMA blocking alternative
  tft.pushImage(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight, pDraw->pPixels);  // Blocking, so only returns when image block is drawn
#endif
  return 1;
}

unsigned long start_time;
unsigned long current_time;
unsigned int current_frame=0;
unsigned int old_frame=0;
unsigned long current_position;
unsigned long old_time;
bool update_flg=false;
bool flg=true;

  bool playWAV(const char* soundFile, int speakerPin, int sampleRate, int wait, int FPS) {
    fsFile = LittleFS.open(soundFile, "r");
    if (!fsFile) {
      Serial.println("Failed to open sound file!");
      return false;
    }
    // WAVファイルのヘッダをスキップ
    fsFile.seek(44, SeekSet);
    start_time = millis();
    flg=true;
    while (fsFile.available()) {
      uint8_t sample = fsFile.read();
      pwm_set_gpio_level(speakerPin, sample);
      delayMicroseconds(wait);
      sleep_us(1000000 / sampleRate);
      current_time = (float)millis()-start_time;
      current_frame = (int)current_time/1000/FPS; //本来は100だけど150くらいがちょうどいい
    }
    Serial.println("End of playWAV!");
    if(current_frame!=old_frame){
      old_frame=current_frame;
      //関数呼び出してここで画像の更新を行う
      update_flg=true;
      // Update_Frame(current_frame);
      old_time = millis();
    }
    // LFsFile.close();
    return true;
  }

bool closeWAV(const char* soundFile){
  current_frame=0;
  old_frame=0;
  update_flg=false;
  flg=false;
  Serial.println("End of file!!!");
  // ファイルを削除します
  LittleFS.remove(soundFile);
  delay(5000); // ファイル削除の待機時間
  fsFile.close();
  vFile.close();
  aFile.close();
  return true;
}

bool setVIDEO(const char* videoFile, size_t bufferSize, int x, int y, int w, int h) {
    
    vFile = pb.sd.open(videoFile, O_RDONLY);
    if (!vFile) {
      Serial.println("Failed to open mjpeg file!");
      return false;
    }

    uint8_t *mjpeg_buf = (uint8_t*)malloc(bufferSize);

    if (!mjpeg_buf) {
      Serial.println("vFile.close");
      vFile.close();
      return false;
    }else{
      setup(&vFile, mjpeg_buf, JPEGDraw, false, x, y, w, h); // setup
    }

    return true;
  }

bool playAVI() {

    if (flg==false) {
      Serial.println("End of file");

      tft.fillScreen(TFT_BLACK);
      return false;
    }

    Serial.println("Video playing...");
    readVideoBuf();
    drawJpg();
    return true;
  }

  bool setup(
      FsFile* input, uint8_t *mjpeg_buf, JPEG_DRAW_CALLBACK *pfnDraw, bool useBigEndian,
      int x, int y, int widthLimit, int heightLimit)
  {
    _input = input;
    _mjpeg_buf = mjpeg_buf;
    _pfnDraw = pfnDraw;
    _useBigEndian = useBigEndian;
    _x = x;
    _y = y;
    _widthLimit = widthLimit;
    _heightLimit = heightLimit;
    _inputindex = 0;

    _read_buf = (uint8_t *)malloc(READ_BUFFER_SIZE);

    return true;
  }

  bool readVideoBuf()
  {
    if (_inputindex == 0)
    {
      _buf_read = _input->readBytes(_read_buf, READ_BUFFER_SIZE);
      _inputindex += _buf_read;
    }
    _mjpeg_buf_offset = 0;
    int i = 0;
    bool found_00dc = true;
    bool found_FFD8 = false;

    //00dcチャンクを探すループ
    while ((_buf_read > 0) && (!found_00dc))
    {
      i = 0;
      while ((i < _buf_read) && (!found_00dc))
      {
        // 00dcチャンクIDを探す
        if ((_read_buf[i] == 0x30) && (_read_buf[i + 1] == 0x30) && (_read_buf[i + 2] == 0x64) && (_read_buf[i + 3] == 0x63))
        {
          found_00dc = true;
        }
        ++i;
      }
      if (found_00dc)
      {
        --i; // 読み込み位置を調整
      }
      else
      {
        _buf_read = _input->readBytes(_read_buf, READ_BUFFER_SIZE); // 次のバッファを読み込む
      }
    }
    if(found_00dc)
    {
    while ((_buf_read > 0) && (found_00dc) && (!found_FFD8))
    {
      i = 0;
      while ((i < _buf_read) && (!found_FFD8))
      {
        if ((_read_buf[i] == 0xFF) && (_read_buf[i + 1] == 0xD8)) // JPEG header
        {
          // Serial.printf("Found FFD8 at: %d.\n", i);
          found_FFD8 = true;
        }
        ++i;
      }
      if (found_FFD8)
      {
        --i;
      }
      else
      {
        _buf_read = _input->readBytes(_read_buf, READ_BUFFER_SIZE);
      }
    }
    uint8_t *_p = _read_buf + i;
    _buf_read -= i;
    bool found_FFD9 = false;
    if (_buf_read > 0)
    {
      i = 3;
      while ((_buf_read > 0) && (!found_FFD9))
      {
        if ((_mjpeg_buf_offset > 0) && (_mjpeg_buf[_mjpeg_buf_offset - 1] == 0xFF) && (_p[0] == 0xD9)) // JPEG trailer
        {
          // Serial.printf("Found FFD9 at: %d.\n", i);
          found_FFD9 = true;
        }
        else
        {
          while ((i < _buf_read) && (!found_FFD9))
          {
            if ((_p[i] == 0xFF) && (_p[i + 1] == 0xD9)) // JPEG trailer
            {
              found_FFD9 = true;
              ++i;
            }
            ++i;
          }
        }

        // Serial.printf("i: %d\n", i);
        memcpy(_mjpeg_buf + _mjpeg_buf_offset, _p, i);
        _mjpeg_buf_offset += i;
        size_t o = _buf_read - i;
        if (o > 0)
        {
          // Serial.printf("o: %d\n", o);
          memcpy(_read_buf, _p + i, o);
          _buf_read = _input->readBytes(_read_buf + o, READ_BUFFER_SIZE - o);
          _p = _read_buf;
          _inputindex += _buf_read;
          _buf_read += o;
          // Serial.printf("_buf_read: %d\n", _buf_read);
        }
        else
        {
          _buf_read = _input->readBytes(_read_buf, READ_BUFFER_SIZE);
          _p = _read_buf;
          _inputindex += _buf_read;
        }
        i = 0;
      }
      }
      if (found_FFD9)
      {
        return true;
      }
    }

    return false;
  }

  bool drawJpg()
  {
    _remain = _mjpeg_buf_offset;
    _jpeg.openRAM(_mjpeg_buf, _remain, _pfnDraw);
    if (_scale == -1)
    {
      // scale to fit height
      int iMaxMCUs;
      int w = _jpeg.getWidth();
      int h = _jpeg.getHeight();
      float ratio = (float)h / _heightLimit;
      if (ratio <= 1)
      {
        _scale = 0;
        iMaxMCUs = _widthLimit / 16;
      }
      else if (ratio <= 2)
      {
        _scale = JPEG_SCALE_HALF;
        iMaxMCUs = _widthLimit / 8;
        w /= 2;
        h /= 2;
      }
      else if (ratio <= 4)
      {
        _scale = JPEG_SCALE_QUARTER;
        iMaxMCUs = _widthLimit / 4;
        w /= 4;
        h /= 4;
      }
      else
      {
        _scale = JPEG_SCALE_EIGHTH;
        iMaxMCUs = _widthLimit / 2;
        w /= 8;
        h /= 8;
      }
      _jpeg.setMaxOutputSize(iMaxMCUs);
      _x = (w > _widthLimit) ? 0 : ((_widthLimit - w) / 2);
      _y = (_heightLimit - h) / 2;
    }
    if (_useBigEndian)
    {
      _jpeg.setPixelType(RGB565_BIG_ENDIAN);
    }
    _jpeg.decode(_x, _y, _scale);
    _jpeg.close();

    return true;
  }

private:

  // TFT_eSPI tft;
  FsFile vFile;
  FsFile aFile;
  File fsFile;

  // ファイルサイズを保存する変数
  uint32_t fileSize = 0;
  uint8_t *_mjpeg_buf;

  JPEGDEC _jpeg;
  
  Stream *_input;
  
  JPEG_DRAW_CALLBACK *_pfnDraw;
  bool _useBigEndian;
  int _x;
  int _y;
  int _widthLimit;
  int _heightLimit;

  uint8_t *_read_buf;
  int32_t _mjpeg_buf_offset = 0;

  int _scale = -1;

  int32_t _inputindex = 0;
  int32_t _buf_read;
  int32_t _remain = 0;
};

#endif // _AVPLAYER_H_
