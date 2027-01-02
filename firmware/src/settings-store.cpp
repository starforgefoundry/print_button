#include "settings-store.h"

#include <Preferences.h>

#ifndef DEFAULT_WIFI_SSID
#define DEFAULT_WIFI_SSID ""
#endif
#ifndef DEFAULT_WIFI_PASSWORD
#define DEFAULT_WIFI_PASSWORD ""
#endif
#ifndef DEFAULT_SERVER_URL
#define DEFAULT_SERVER_URL ""
#endif

namespace {
constexpr const char *NAMESPACE = "printbutton";
constexpr const char *KEY_WIFI_SSID = "wifiSsid";
constexpr const char *KEY_WIFI_PASSWORD = "wifiPass";
constexpr const char *KEY_SERVER_URL = "serverUrl";
constexpr const char *KEY_TOKEN = "token";
}  // namespace

Settings SettingsStore::load() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);
  Settings settings;
  settings.wifiSsid = prefs.getString(KEY_WIFI_SSID, DEFAULT_WIFI_SSID);
  settings.wifiPassword = prefs.getString(KEY_WIFI_PASSWORD, DEFAULT_WIFI_PASSWORD);
  settings.serverUrl = prefs.getString(KEY_SERVER_URL, DEFAULT_SERVER_URL);
  settings.token = prefs.getString(KEY_TOKEN, "");
  prefs.end();
  return settings;
}

void SettingsStore::saveWifi(const String &ssid, const String &password) {
  Preferences prefs;
  prefs.begin(NAMESPACE, false);
  prefs.putString(KEY_WIFI_SSID, ssid);
  prefs.putString(KEY_WIFI_PASSWORD, password);
  prefs.end();
}

void SettingsStore::saveServer(const String &url, const String &token) {
  Preferences prefs;
  prefs.begin(NAMESPACE, false);
  prefs.putString(KEY_SERVER_URL, url);
  prefs.putString(KEY_TOKEN, token);
  prefs.end();
}
