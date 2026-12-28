#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "button-app.h"
#include "display.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace {
constexpr int SCREEN_WIDTH = 128;
constexpr int SCREEN_HEIGHT = 32;
constexpr int SCALE = 4;
constexpr int MARGIN = 24;
constexpr int LED_RADIUS = 20;
constexpr int LED_AREA = 2 * LED_RADIUS + MARGIN;
constexpr int IMAGE_WIDTH = SCREEN_WIDTH * SCALE + 2 * MARGIN + LED_AREA;
constexpr int IMAGE_HEIGHT = SCREEN_HEIGHT * SCALE + 2 * MARGIN;
constexpr int CHANNELS = 3;
constexpr uint32_t CASE_COLOR = 0x3A3A3E;
constexpr uint32_t GLASS_COLOR = 0x000000;
constexpr uint32_t PIXEL_COLOR = 0xE8F6FF;
constexpr uint32_t FULL_BRIGHTNESS_MS = 1000;

struct Screen {
  std::string name;
  std::function<void(ButtonApp &)> prepare;
  uint32_t at = 0;
  bool buttonDown = false;
};

uint8_t onByte(u8x8_t *, uint8_t, uint8_t, void *) { return 1; }

class Picture {
 public:
  Picture() : pixels_(IMAGE_WIDTH * IMAGE_HEIGHT * CHANNELS) {}

  void set(int x, int y, uint32_t color) {
    uint8_t *pixel = &pixels_[(y * IMAGE_WIDTH + x) * CHANNELS];
    pixel[0] = color >> 16;
    pixel[1] = color >> 8;
    pixel[2] = color;
  }

  bool save(const std::string &path) const {
    return stbi_write_png(path.c_str(), IMAGE_WIDTH, IMAGE_HEIGHT, CHANNELS, pixels_.data(), IMAGE_WIDTH * CHANNELS);
  }

 private:
  std::vector<uint8_t> pixels_;
};

Picture compose(u8g2_t *screen, uint32_t ledColor) {
  Picture picture;
  const int ledX = IMAGE_WIDTH - MARGIN - LED_RADIUS;
  const int ledY = IMAGE_HEIGHT / 2;
  for (int y = 0; y < IMAGE_HEIGHT; y++) {
    for (int x = 0; x < IMAGE_WIDTH; x++) {
      const int screenX = x - MARGIN;
      const int screenY = y - MARGIN;
      const bool onGlass = screenX >= 0 && screenX < SCREEN_WIDTH * SCALE && screenY >= 0 && screenY < SCREEN_HEIGHT * SCALE;
      const bool onLed = (x - ledX) * (x - ledX) + (y - ledY) * (y - ledY) <= LED_RADIUS * LED_RADIUS;
      if (onGlass) {
        const bool lit = u8x8_capture_get_pixel_1(screenX / SCALE, screenY / SCALE, u8g2_GetBufferPtr(screen), SCREEN_WIDTH / 8);
        picture.set(x, y, lit ? PIXEL_COLOR : GLASS_COLOR);
      } else {
        picture.set(x, y, onLed ? ledColor : CASE_COLOR);
      }
    }
  }
  return picture;
}

std::string stateJson(const std::string &color, const std::string &pattern, const std::string &line1,
                      const std::string &line2, const std::string &press = "null", const std::string &identify = "false") {
  return R"({"v":1,"etag":"1","led":{"color":")" + color + R"(","pattern":")" + pattern + R"("},"lines":[")" + line1 +
         R"(",")" + line2 + R"("],"press":)" + press + R"(,"identify":)" + identify + "}";
}

std::function<void(ButtonApp &)> server(const std::string &json) {
  return [json](ButtonApp &app) {
    app.setLink(Link::ONLINE, "");
    app.onReply(0, {}, {200, json});
  };
}

std::function<void(ButtonApp &)> local(Link link, const std::string &address, CallError error = CallError::NONE) {
  return [=](ButtonApp &app) {
    app.setLink(link, address);
    if (error != CallError::NONE) app.onReply(0, {}, {0, "", error});
  };
}

std::vector<Screen> allScreens() {
  const std::string clearBed = R"({"action":"clear_bed","bed_rev":41,"hold_ms":1000})";
  const std::string cancelClear = R"({"action":"cancel_clear","bed_rev":42,"hold_ms":0})";
  const std::string plateReady = stateJson("00ff00", "pulse", "Bracket v3 x4", "Done - hold", clearBed);
  return {
      {"setup-wifi", local(Link::SETUP, "printbutton-a1b2c3")},
      {"setup-server", local(Link::SETUP, "192.0.2.17")},
      {"no-wifi", local(Link::NO_WIFI, "printbutton-a1b2c3")},
      {"no-server", local(Link::ONLINE, "", CallError::NO_ANSWER)},
      {"setup-token", local(Link::ONLINE, "192.0.2.17", CallError::BAD_TOKEN)},
      {"unbound", server(stateJson("8000ff", "solid", "No printer", "b7k2q9"))},
      {"offline", server(stateJson("ff0000", "slow", "P1S 2", "Offline"))},
      {"idle", server(stateJson("000000", "off", "P1S 2", "Idle"))},
      {"printing", server(stateJson("0000ff", "solid", "2/5 Rover arm", "45%  1h12m"))},
      {"printing-long-name", server(stateJson("0000ff", "solid", "2/5 Rover arm with long bracket", "45%  1h12m"))},
      {"printing-long-name-end", server(stateJson("0000ff", "solid", "2/5 Rover arm with long bracket", "45%  1h12m")), 5000},
      {"paused", server(stateJson("ffff00", "solid", "Rover arm", "Paused"))},
      {"needs-person", server(stateJson("ff0000", "fast", "Rover arm", "Filament out"))},
      {"check", server(stateJson("ff0000", "fast", "P1S 2", "Check - Orion"))},
      {"maintenance", server(stateJson("ffffff", "solid", "P1S 2", "Maintenance"))},
      {"plate-ready", server(plateReady)},
      {"plate-ready-failed", server(stateJson("00ff00", "pulse", "Bracket v3 x4", "Failed - hold", clearBed))},
      {"plate-ready-holding", server(plateReady), 600, true},
      {"clear-pending", server(stateJson("00ff00", "fast", "Rover arm", "Start in 12s", cancelClear))},
      {"clear-pending-empty", server(stateJson("00ff00", "fast", "No next plate", "Start in 12s", cancelClear))},
      {"identify", server(stateJson("000000", "off", "P1S 2", "Idle", "null", "true"))},
  };
}
}  // namespace

int main(int argc, char **argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: program <output folder>\n");
    return 2;
  }
  u8g2_t screen;
  u8g2_Setup_ssd1306_i2c_128x32_univision_f(&screen, U8G2_R0, onByte, onByte);

  for (const Screen &item : allScreens()) {
    ButtonApp app;
    Display display;
    item.prepare(app);
    display.draw(&screen, app.tick(0, false), 0);
    app.tick(0, item.buttonDown);
    const View view = app.tick(item.at, item.buttonDown);
    display.draw(&screen, view, item.at);
    const bool pulse = view.led.pattern == LedPattern::PULSE;
    const Picture picture = compose(&screen, ledColorAt(view.led, pulse ? FULL_BRIGHTNESS_MS : 0));
    if (!picture.save(std::string(argv[1]) + "/" + item.name + ".png")) return 1;
  }
  return 0;
}
