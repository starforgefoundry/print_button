#include "button-app.h"

#include <algorithm>

namespace {
constexpr int MAX_FAILED_CALLS = 3;
constexpr uint32_t CYAN = 0x00C8FF;
constexpr uint32_t WHITE = 0xFFFFFF;

enum HttpStatus { HTTP_OK = 200, HTTP_NOT_MODIFIED = 304, HTTP_UNAUTHORIZED = 401, HTTP_STALE = 409 };

using Lock = std::lock_guard<std::mutex>;
}  // namespace

const char *callErrorText(CallError error) {
  switch (error) {
    case CallError::NONE:
      return "";
    case CallError::NO_ANSWER:
      return "No answer";
    case CallError::NO_TIME:
      return "No time (NTP)";
    case CallError::BAD_CERTIFICATE:
      return "Bad certificate";
    case CallError::BAD_TOKEN:
      return "Token refused";
    case CallError::BAD_REPLY:
      return "Bad reply";
  }
  return "";
}

void ButtonApp::setLink(Link link, const std::string &address) {
  Lock lock(mutex_);
  address_ = address;
  if (link == link_) return;
  link_ = link;
  reset();
}

void ButtonApp::restart() {
  Lock lock(mutex_);
  reset();
}

View ButtonApp::tick(uint32_t now, bool buttonDown) {
  Lock lock(mutex_);
  updatePress(now, buttonDown);
  view_ = compose(now);
  shownPress_ = permittedPress();
  return view_;
}

std::optional<Call> ButtonApp::nextCall(uint32_t now) const {
  Lock lock(mutex_);
  if (link_ != Link::ONLINE) return std::nullopt;
  if (sending_) return Call{sending_, ""};
  const uint32_t pollMs = state_ ? state_->pollMs : DEFAULT_POLL_MS;
  if (lastPollAt_ && now - *lastPollAt_ < pollMs) return std::nullopt;
  return Call{std::nullopt, state_ ? state_->etag : ""};
}

void ButtonApp::onReply(uint32_t now, const Call &call, const Reply &reply) {
  Lock lock(mutex_);
  lastPollAt_ = now;
  if (call.press) sending_.reset();

  if (reply.error != CallError::NONE) return fail(reply.error);
  if (reply.status == HTTP_UNAUTHORIZED) return fail(CallError::BAD_TOKEN);
  if (reply.status == HTTP_NOT_MODIFIED && state_) return accept(*state_);
  if (reply.status == HTTP_OK || reply.status == HTTP_STALE) {
    if (const auto state = ButtonState::parse(reply.body)) return accept(*state);
  }
  fail(CallError::BAD_REPLY);
}

View ButtonApp::view() const {
  Lock lock(mutex_);
  return view_;
}

CallError ButtonApp::error() const {
  Lock lock(mutex_);
  return error_;
}

void ButtonApp::reset() {
  state_.reset();
  sending_.reset();
  lastPollAt_.reset();
  failedCalls_ = 0;
  error_ = CallError::NONE;
}

void ButtonApp::accept(const ButtonState &state) {
  state_ = state;
  failedCalls_ = 0;
  error_ = CallError::NONE;
}

void ButtonApp::fail(CallError error) {
  error_ = error;
  failedCalls_ = error == CallError::BAD_TOKEN ? MAX_FAILED_CALLS : std::min(failedCalls_ + 1, MAX_FAILED_CALLS);
  if (failedCalls_ < MAX_FAILED_CALLS) return;
  state_.reset();
  sending_.reset();
}

void ButtonApp::updatePress(uint32_t now, bool buttonDown) {
  const bool pressStarts = buttonDown && !wasDown_;
  wasDown_ = buttonDown;

  const auto permitted = permittedPress();
  if (pressStarts && permitted && permitted == shownPress_) hold_ = Hold{*permitted, now};

  if (!hold_) return;
  if (!buttonDown || !(permitted == hold_->press)) {
    hold_.reset();
  } else if (now - hold_->startedAt >= hold_->press.requiredHoldMs()) {
    sending_ = hold_->press;
    hold_.reset();
  }
}

std::optional<Press> ButtonApp::permittedPress() const {
  return state_ && !sending_ ? state_->press : std::nullopt;
}

View ButtonApp::compose(uint32_t now) const {
  if (link_ == Link::SETUP) return {{"Setup", address_}, {CYAN, LedPattern::PULSE}};
  if (link_ == Link::NO_WIFI) return {{"No Wi-Fi", address_}, {CYAN, LedPattern::FAST}};
  if (!state_ && error_ == CallError::BAD_TOKEN) {
    return {{"Setup", callErrorText(error_) + (" " + address_)}, {CYAN, LedPattern::PULSE}};
  }
  if (!state_) return {{"No server", callErrorText(error_)}, {CYAN, LedPattern::SLOW}};

  View view{state_->lines, state_->led};
  if (state_->identify) view.led = {WHITE, LedPattern::FAST};
  if (hold_) view.hold = float(now - hold_->startedAt) / hold_->press.requiredHoldMs();
  if (sending_ && sending_->requiredHoldMs() > 0) view.hold = 1;
  return view;
}
