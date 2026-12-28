#pragma once

#include <mutex>

#include "button-state.h"

enum class Link { SETUP, NO_WIFI, ONLINE };

enum class CallError { NONE, NO_ANSWER, NO_TIME, BAD_CERTIFICATE, BAD_TOKEN, BAD_REPLY };

const char *callErrorText(CallError error);

struct Call {
  std::optional<Press> press;
  std::string etag;
};

struct Reply {
  int status = 0;
  std::string body;
  CallError error = CallError::NONE;
};

struct View {
  Lines lines;
  Led led;
  float hold = 0;
};

class ButtonApp {
 public:
  void setLink(Link link, const std::string &address);
  void restart();
  View tick(uint32_t now, bool buttonDown);
  std::optional<Call> nextCall(uint32_t now) const;
  void onReply(uint32_t now, const Call &call, const Reply &reply);
  View view() const;
  CallError error() const;

 private:
  struct Hold {
    Press press;
    uint32_t startedAt;
  };

  void reset();
  void accept(const ButtonState &state);
  void fail(CallError error);
  void updatePress(uint32_t now, bool buttonDown);
  std::optional<Press> permittedPress() const;
  View compose(uint32_t now) const;

  mutable std::mutex mutex_;
  Link link_ = Link::NO_WIFI;
  std::string address_;
  std::optional<ButtonState> state_;
  std::optional<uint32_t> lastPollAt_;
  int failedCalls_ = 0;
  CallError error_ = CallError::NONE;

  bool wasDown_ = false;
  std::optional<Press> shownPress_;
  std::optional<Hold> hold_;
  std::optional<Press> sending_;
  View view_;
};
