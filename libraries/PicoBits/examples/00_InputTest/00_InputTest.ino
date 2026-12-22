#include <PicoBits.h>

void setup() {
  Serial.begin(115200);
  pb.begin();

  tft.setFont(&fonts::lgfxJapanGothic_16);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("ボタン/スティックを押してください", 120, 40);
  tft.drawString(pb.boardName(), 120, 220);
}

void loop() {
  pb.update();

  const char* label = nullptr;
  if (pb.joyUp())     label = "UP";
  if (pb.joyDown())   label = "DOWN";
  if (pb.joyLeft())   label = "LEFT";
  if (pb.joyRight())  label = "RIGHT";
  if (pb.joyCenter()) label = "CENTER";
  if (pb.btnA())      label = "A";
  if (pb.btnB())      label = "B";

  if (label) {
    tft.fillRect(40, 90, 160, 60, TFT_DARKGREEN);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
    tft.drawString(label, 120, 120);
  }
  delay(20);
}
