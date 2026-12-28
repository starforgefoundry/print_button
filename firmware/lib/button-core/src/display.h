#pragma once

#include <clib/u8g2.h>

#include "button-app.h"

class Marquee {
 public:
  int offsetAt(const std::string &text, uint32_t now);

 private:
  std::string text_;
  uint32_t startedAt_ = 0;
};

class Display {
 public:
  void draw(u8g2_t *screen, const View &view, uint32_t now);

 private:
  std::array<Marquee, 2> marquees_;
};
