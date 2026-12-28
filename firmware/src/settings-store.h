#pragma once

#include <Arduino.h>

struct Settings {
  String wifiSsid;
  String wifiPassword;
  String serverUrl;
  String token;
};

class SettingsStore {
 public:
  Settings load();
  void saveWifi(const String &ssid, const String &password);
  void saveServer(const String &url, const String &token);
};
