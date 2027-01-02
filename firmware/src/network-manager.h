#pragma once

#include <ArduinoJson.h>
#include <DNSServer.h>

#include "settings-store.h"

class NetworkManager {
 public:
  void begin(const Settings &settings);
  void loop();
  void scanNetworks(JsonArray out);

  const String &hostname() const { return hostname_; }
  bool hasCredentials() const { return hasCredentials_; }
  bool setupPortalActive() const { return portalActive_; }
  bool connected() const;
  String ipAddress() const;

 private:
  void startPortal();
  void stopPortal();
  void startMdns();

  DNSServer dns_;
  String hostname_;
  bool hasCredentials_ = false;
  bool portalActive_ = false;
  bool mdnsStarted_ = false;
  uint32_t disconnectedSince_ = 0;
};
