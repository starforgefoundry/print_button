#include "display.h"

#include <algorithm>

namespace {
constexpr int WIDTH = 128;
constexpr int LINE_HEIGHT = 16;
constexpr int GLYPH_WIDTH = 8;
constexpr uint32_t PAUSE_MS = 1500;
constexpr uint32_t MS_PER_PIXEL = 25;
constexpr int BAR_TOP = 18;
constexpr int BAR_HEIGHT = 13;
constexpr int BAR_BORDER = 2;
}  // namespace

int Marquee::offsetAt(const std::string &text, uint32_t now) {
  if (text != text_) {
    text_ = text;
    startedAt_ = now;
  }
  const int hidden = std::max(0, int(text.size()) * GLYPH_WIDTH - WIDTH);
  const uint32_t moveMs = hidden * MS_PER_PIXEL;
  const uint32_t elapsed = (now - startedAt_) % (PAUSE_MS + moveMs + PAUSE_MS);
  if (elapsed < PAUSE_MS) return 0;
  return std::min<int>(hidden, (elapsed - PAUSE_MS) / MS_PER_PIXEL);
}

void Display::draw(u8g2_t *screen, const View &view, uint32_t now) {
  u8g2_ClearBuffer(screen);
  u8g2_SetFont(screen, u8g2_font_spleen8x16_mr);
  u8g2_SetFontPosTop(screen);
  for (size_t i = 0; i < view.lines.size(); i++) {
    const int offset = marquees_[i].offsetAt(view.lines[i], now);
    if (i > 0 && view.hold > 0) continue;
    u8g2_DrawStr(screen, -offset, i * LINE_HEIGHT, view.lines[i].c_str());
  }
  if (view.hold > 0) {
    const int inner = WIDTH - 2 * BAR_BORDER;
    u8g2_DrawFrame(screen, 0, BAR_TOP, WIDTH, BAR_HEIGHT);
    u8g2_DrawBox(screen, BAR_BORDER, BAR_TOP + BAR_BORDER, inner * std::min(view.hold, 1.0f),
                 BAR_HEIGHT - 2 * BAR_BORDER);
  }
}
