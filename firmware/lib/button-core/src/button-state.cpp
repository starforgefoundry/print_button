#include "button-state.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
constexpr int PROTOCOL_VERSION = 1;
constexpr uint32_t MIN_POLL_MS = 500;
constexpr uint32_t MAX_POLL_MS = 30000;
constexpr uint32_t SLOW_PHASE_MS = 1000;
constexpr uint32_t FAST_PHASE_MS = 125;
constexpr uint32_t MIN_CLEAR_HOLD_MS = 1000;
constexpr uint32_t PULSE_PERIOD_MS = 2000;
constexpr float PULSE_FLOOR = 0.1f;
constexpr float TAU = 6.2831853f;
constexpr int HEX_RADIX = 16;
constexpr char FIRST_PRINTABLE = ' ';
constexpr char LAST_PRINTABLE = '~';
constexpr char REPLACEMENT = '?';

constexpr const char *ACTION_CLEAR_BED = "clear_bed";
constexpr const char *ACTION_CANCEL_CLEAR = "cancel_clear";

LedPattern parsePattern(const std::string &name) {
  if (name == "off") return LedPattern::OFF;
  if (name == "slow") return LedPattern::SLOW;
  if (name == "fast") return LedPattern::FAST;
  if (name == "pulse") return LedPattern::PULSE;
  return LedPattern::SOLID;
}

std::optional<Press> parsePress(JsonVariantConst json) {
  if (!json["bed_rev"].is<int64_t>() || !json["hold_ms"].is<uint32_t>()) return std::nullopt;
  const int64_t bedRev = json["bed_rev"];
  const uint32_t holdMs = json["hold_ms"];
  const std::string action = json["action"] | "";
  if (action == ACTION_CLEAR_BED) return Press{PressAction::CLEAR_BED, bedRev, holdMs};
  if (action == ACTION_CANCEL_CLEAR) return Press{PressAction::CANCEL_CLEAR, bedRev, holdMs};
  return std::nullopt;
}

std::string toAscii(std::string text) {
  std::replace_if(
      text.begin(), text.end(), [](char c) { return c < FIRST_PRINTABLE || c > LAST_PRINTABLE; }, REPLACEMENT);
  return text;
}

uint32_t scale(uint32_t color, float factor) {
  auto channel = [&](int shift) { return uint32_t(((color >> shift) & 0xFF) * factor) << shift; };
  return channel(16) | channel(8) | channel(0);
}
}  // namespace

uint32_t ledColorAt(const Led &led, uint32_t now) {
  switch (led.pattern) {
    case LedPattern::OFF:
      return 0;
    case LedPattern::SOLID:
      return led.color;
    case LedPattern::SLOW:
      return (now / SLOW_PHASE_MS) % 2 == 0 ? led.color : 0;
    case LedPattern::FAST:
      return (now / FAST_PHASE_MS) % 2 == 0 ? led.color : 0;
    case LedPattern::PULSE: {
      const float phase = float(now % PULSE_PERIOD_MS) / PULSE_PERIOD_MS;
      return scale(led.color, PULSE_FLOOR + (1 - PULSE_FLOOR) * (0.5f - 0.5f * std::cos(phase * TAU)));
    }
  }
  return 0;
}

uint32_t Press::requiredHoldMs() const {
  return action == PressAction::CLEAR_BED ? std::max(holdMs, MIN_CLEAR_HOLD_MS) : holdMs;
}

std::string Press::toJson() const {
  JsonDocument doc;
  doc["action"] = action == PressAction::CLEAR_BED ? ACTION_CLEAR_BED : ACTION_CANCEL_CLEAR;
  doc["bed_rev"] = bedRev;
  doc["hold_ms"] = holdMs;
  std::string json;
  serializeJson(doc, json);
  return json;
}

std::optional<ButtonState> ButtonState::parse(const std::string &json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return std::nullopt;
  if (doc["v"] != PROTOCOL_VERSION || !doc["lines"].is<JsonArrayConst>()) return std::nullopt;

  ButtonState state;
  state.etag = doc["etag"] | "";
  state.led.color = std::strtoul(doc["led"]["color"] | "0", nullptr, HEX_RADIX);
  state.led.pattern = parsePattern(doc["led"]["pattern"] | "");
  for (size_t i = 0; i < state.lines.size(); i++) state.lines[i] = toAscii(doc["lines"][i] | "");
  state.press = parsePress(doc["press"]);
  state.identify = doc["identify"] | false;
  state.pollMs = std::clamp<uint32_t>(doc["poll_ms"] | DEFAULT_POLL_MS, MIN_POLL_MS, MAX_POLL_MS);
  return state;
}
