#include "panel.h"

#ifndef OLED_SDA_PIN
#define OLED_SDA_PIN 2
#endif
#ifndef OLED_SCL_PIN
#define OLED_SCL_PIN 1
#endif

namespace {
constexpr uint8_t LED_PIN = 35;
constexpr uint8_t BUTTON_PIN = 41;
constexpr uint8_t LED_COUNT = 1;
constexpr uint8_t BRIGHTNESS = 80;
constexpr uint32_t I2C_CLOCK_HZ = 400000;
constexpr size_t BYTES_PER_TILE = 8;
constexpr uint32_t FRAME_MS = 10;
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t TASK_STACK = 8192;
constexpr UBaseType_t TASK_PRIORITY = 2;
}  // namespace

Panel::Panel(ButtonApp &app)
    : app_(app),
      pixel_(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800),
      oled_(U8G2_R0, U8X8_PIN_NONE, OLED_SCL_PIN, OLED_SDA_PIN) {}

void Panel::begin() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pixel_.begin();
  pixel_.setBrightness(BRIGHTNESS);
  oled_.setBusClock(I2C_CLOCK_HZ);
  oled_.begin();
  xTaskCreate(taskEntry, "panel", TASK_STACK, this, TASK_PRIORITY, nullptr);
}

void Panel::taskEntry(void *self) { static_cast<Panel *>(self)->run(); }

void Panel::run() {
  for (;;) {
    const uint32_t now = millis();
    const View view = app_.tick(now, readButton(now));
    showLed(ledColorAt(view.led, now));
    showScreen(view, now);
    vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
  }
}

bool Panel::readButton(uint32_t now) {
  const bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down == buttonDown_) {
    buttonStableAt_ = now;
  } else if (now - buttonStableAt_ >= DEBOUNCE_MS) {
    buttonDown_ = down;
  }
  return buttonDown_;
}

void Panel::showLed(uint32_t color) {
  pixel_.setPixelColor(0, color);
  pixel_.show();
}

void Panel::showScreen(const View &view, uint32_t now) {
  display_.draw(oled_.getU8g2(), view, now);
  const uint8_t *buffer = oled_.getBufferPtr();
  const size_t size = BYTES_PER_TILE * oled_.getBufferTileWidth() * oled_.getBufferTileHeight();
  const std::vector<uint8_t> screen(buffer, buffer + size);
  if (screen == shownScreen_) return;
  shownScreen_ = screen;
  oled_.sendBuffer();
}
