#include "network-manager.h"

#include <ESPmDNS.h>
#include <WiFi.h>

namespace {
constexpr const char *HOSTNAME_PREFIX = "printbutton-";
constexpr const char *NTP_SERVERS[] = {"pool.ntp.org", "time.cloudflare.com"};
constexpr uint16_t DNS_PORT = 53;
constexpr uint32_t PORTAL_AFTER_MS = 20000;

String chipSuffix() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char suffix[7];
  snprintf(suffix, sizeof(suffix), "%02x%02x%02x", mac[3], mac[4], mac[5]);
  return suffix;
}
}  // namespace

void NetworkManager::begin(const Settings &settings) {
  WiFi.mode(WIFI_STA);
  hostname_ = HOSTNAME_PREFIX + chipSuffix();
  WiFi.setHostname(hostname_.c_str());
  WiFi.setAutoReconnect(true);
  configTime(0, 0, NTP_SERVERS[0], NTP_SERVERS[1]);

  hasCredentials_ = settings.wifiSsid.length() > 0;
  disconnectedSince_ = millis();
  if (hasCredentials_) {
    WiFi.begin(settings.wifiSsid.c_str(), settings.wifiPassword.c_str());
  } else {
    startPortal();
  }
}

void NetworkManager::loop() {
  if (portalActive_) dns_.processNextRequest();

  if (connected()) {
    disconnectedSince_ = millis();
    if (portalActive_) stopPortal();
    if (!mdnsStarted_) startMdns();
    return;
  }

  if (!portalActive_ && millis() - disconnectedSince_ >= PORTAL_AFTER_MS) startPortal();
}

bool NetworkManager::connected() const { return WiFi.isConnected(); }

String NetworkManager::ipAddress() const {
  return connected() ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
}

void NetworkManager::startPortal() {
  WiFi.mode(hasCredentials_ ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(hostname_.c_str());
  dns_.start(DNS_PORT, "*", WiFi.softAPIP());
  portalActive_ = true;
  if (!mdnsStarted_) startMdns();
}

void NetworkManager::stopPortal() {
  dns_.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  portalActive_ = false;
}

void NetworkManager::startMdns() { mdnsStarted_ = MDNS.begin(hostname_.c_str()); }

void NetworkManager::scanNetworks(JsonArray out) {
  int count = WiFi.scanNetworks();
  for (int i = 0; i < count; i++) {
    JsonObject network = out.add<JsonObject>();
    network["ssid"] = WiFi.SSID(i);
    network["rssi"] = WiFi.RSSI(i);
    network["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
}
