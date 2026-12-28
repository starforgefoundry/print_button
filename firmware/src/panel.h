#pragma once

#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>

#include <vector>

#include "button-app.h"
#include "display.h"

class Panel {
 public:
  explicit Panel(ButtonApp &app);
  void begin();

 private:
  static void taskEntry(void *self);
  void run();
  bool readButton(uint32_t now);
  void showLed(uint32_t color);
  void showScreen(const View &view, uint32_t now);

  ButtonApp &app_;
  Display display_;
  Adafruit_NeoPixel pixel_;
  U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C oled_;
  std::vector<uint8_t> shownScreen_;
  bool buttonDown_ = false;
  uint32_t buttonStableAt_ = 0;
};
