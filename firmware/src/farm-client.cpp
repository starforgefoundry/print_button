#include "farm-client.h"

#include <mbedtls/x509.h>
#include <time.h>

#include <array>

#include "server-address.h"

#ifndef PLAIN_HTTP_HOST
#define PLAIN_HTTP_HOST ""
#endif

extern const uint8_t PLATFORM_CERTIFICATE_BUNDLE[] asm("_binary_x509_crt_bundle_start");

namespace {
constexpr const char *STATE_PATH = "/button/v1/state";
constexpr const char *PRESS_PATH = "/button/v1/press";
constexpr uint16_t TIMEOUT_MS = 4000;
constexpr unsigned long HANDSHAKE_TIMEOUT_S = 8;
constexpr time_t EARLIEST_VALID_TIME = 1767225600;  // 2026-01-01

using CalendarTime = std::array<int, 6>;

CalendarTime toCalendarTime(const mbedtls_x509_time &time) {
  return {time.year, time.mon, time.day, time.hour, time.min, time.sec};
}

CalendarTime currentCalendarTime() {
  const time_t now = time(nullptr);
  tm utc;
  gmtime_r(&now, &utc);
  return {utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec};
}
}  // namespace

int CheckedTlsClient::connect(const char *host, uint16_t port, int32_t timeout) {
  certificateRefused_ = false;
  _lastError = 0;
  if (!WiFiClientSecure::connect(host, port, timeout)) {
    certificateRefused_ = _lastError == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED || _lastError == MBEDTLS_ERR_X509_FATAL_ERROR;
    return 0;
  }
  if (certificateIsCurrent()) return 1;
  certificateRefused_ = true;
  stop();
  return 0;
}

// The mbedTLS build of the Arduino core has MBEDTLS_HAVE_TIME_DATE off and does not check the validity dates:
// https://github.com/espressif/arduino-esp32/blob/2.0.17/tools/sdk/esp32s3/sdkconfig
bool CheckedTlsClient::certificateIsCurrent() {
  const mbedtls_x509_crt *certificate = getPeerCertificate();
  if (!certificate) return false;
  const CalendarTime now = currentCalendarTime();
  return toCalendarTime(certificate->valid_from) <= now && now <= toCalendarTime(certificate->valid_to);
}

FarmClient::FarmClient() {
  tls_.setCACertBundle(PLATFORM_CERTIFICATE_BUNDLE);
  tls_.setHandshakeTimeout(HANDSHAKE_TIMEOUT_S);
  http_.setTimeout(TIMEOUT_MS);
  http_.setConnectTimeout(TIMEOUT_MS);
}

String FarmClient::normalizeUrl(const String &url) {
  return normalizeServerAddress(url.c_str(), PLAIN_HTTP_HOST).value_or("").c_str();
}

void FarmClient::configure(const String &url, const String &token) {
  tls_.stop();
  plain_.stop();
  url_ = normalizeUrl(url);
  token_ = token;
  secure_ = isSecureAddress(url_.c_str());
}

Reply FarmClient::send(const Call &call) {
  if (secure_ && time(nullptr) < EARLIEST_VALID_TIME) return {0, "", CallError::NO_TIME};

  WiFiClient &transport = secure_ ? tls_ : plain_;
  http_.begin(transport, url_ + (call.press ? PRESS_PATH : STATE_PATH));
  http_.addHeader("Authorization", "Bearer " + token_);

  int status;
  if (call.press) {
    http_.addHeader("Content-Type", "application/json");
    status = http_.POST(call.press->toJson().c_str());
  } else {
    if (!call.etag.empty()) http_.addHeader("If-None-Match", call.etag.c_str());
    status = http_.GET();
  }

  Reply reply;
  if (status > 0) {
    reply.status = status;
    if (status != HTTP_CODE_NOT_MODIFIED) reply.body = http_.getString().c_str();
  } else {
    reply.error = secure_ && tls_.certificateRefused() ? CallError::BAD_CERTIFICATE : CallError::NO_ANSWER;
  }
  http_.end();
  return reply;
}
