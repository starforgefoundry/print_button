#pragma once

#include <HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>

#include "button-app.h"

class CheckedTlsClient : public WiFiClientSecure {
 public:
  using WiFiClientSecure::connect;
  int connect(const char *host, uint16_t port, int32_t timeout) override;
  bool certificateRefused() const { return certificateRefused_; }

 private:
  bool certificateIsCurrent();

  bool certificateRefused_ = false;
};

class FarmClient {
 public:
  FarmClient();
  void configure(const String &url, const String &token);
  bool configured() const { return !url_.isEmpty() && !token_.isEmpty(); }
  Reply send(const Call &call);

  static String normalizeUrl(const String &url);

 private:
  CheckedTlsClient tls_;
  WiFiClient plain_;
  HTTPClient http_;
  String url_;
  String token_;
  bool secure_ = true;
};
