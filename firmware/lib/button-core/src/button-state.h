#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

constexpr uint32_t DEFAULT_POLL_MS = 2000;

enum class LedPattern { OFF, SOLID, SLOW, FAST, PULSE };

struct Led {
  uint32_t color = 0;
  LedPattern pattern = LedPattern::SOLID;
};

uint32_t ledColorAt(const Led &led, uint32_t now);

enum class PressAction { CLEAR_BED, CANCEL_CLEAR };

struct Press {
  PressAction action;
  int64_t bedRev;
  uint32_t holdMs;

  bool operator==(const Press &other) const {
    return action == other.action && bedRev == other.bedRev && holdMs == other.holdMs;
  }
  uint32_t requiredHoldMs() const;
  std::string toJson() const;
};

using Lines = std::array<std::string, 2>;

struct ButtonState {
  std::string etag;
  Led led;
  Lines lines;
  std::optional<Press> press;
  bool identify = false;
  uint32_t pollMs = DEFAULT_POLL_MS;

  static std::optional<ButtonState> parse(const std::string &json);
};
