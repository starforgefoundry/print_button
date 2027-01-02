#include "device-controller.h"

#include <WiFi.h>

#include "server-address.h"
#include "web-ui.h"

namespace {
constexpr uint16_t HTTP_PORT = 80;
constexpr uint32_t REBOOT_DELAY_MS = 1000;
constexpr const char *FIRMWARE_VERSION = "2.0.0";
constexpr const char *CONTENT_JSON = "application/json";
constexpr const char *CONTENT_HTML = "text/html";
}  // namespace

DeviceController::DeviceController(Settings &settings, SettingsStore &store, FarmClient &client, ButtonApp &app,
                                   NetworkManager &network)
    : settings_(settings), store_(store), client_(client), app_(app), network_(network), server_(HTTP_PORT) {}

void DeviceController::begin() {
  server_.on("/", HTTP_GET, [this] { serveUi(); });
  server_.on("/api/device", HTTP_GET, [this] { getDevice(); });
  server_.on("/api/server", HTTP_POST, [this] { saveServer(); });
  server_.on("/api/wifi/networks", HTTP_GET, [this] { scanNetworks(); });
  server_.on("/api/wifi", HTTP_POST, [this] { saveWifi(); });
  server_.onNotFound([this] { notFound(); });
  server_.begin();
}

void DeviceController::loop() {
  server_.handleClient();
  if (rebootAt_ && int32_t(millis() - rebootAt_) >= 0) ESP.restart();
}

void DeviceController::serveUi() {
  server_.sendHeader("Content-Encoding", "gzip");
  server_.send_P(200, CONTENT_HTML, reinterpret_cast<const char *>(WEB_UI_GZ), WEB_UI_GZ_LENGTH);
}

void DeviceController::getDevice() {
  JsonDocument doc;
  doc["hostname"] = network_.hostname();
  doc["ip"] = network_.ipAddress();
  doc["mac"] = WiFi.macAddress();
  doc["firmwareVersion"] = FIRMWARE_VERSION;
  doc["setupPortal"] = network_.setupPortalActive();
  doc["wifiSsid"] = settings_.wifiSsid;
  doc["wifiConnected"] = network_.connected();
  doc["rssi"] = WiFi.RSSI();
  doc["serverUrl"] = settings_.serverUrl;
  doc["hasToken"] = !settings_.token.isEmpty();
  const View view = app_.view();
  for (const std::string &line : view.lines) doc["lines"].add(line);
  doc["ledColor"] = view.led.color;
  doc["error"] = callErrorText(app_.error());
  sendJson(200, doc);
}

void DeviceController::saveServer() {
  JsonDocument body;
  if (!readBody(body)) return;

  const String url = FarmClient::normalizeUrl(body["url"] | "");
  if (url.isEmpty()) return sendError(400, "Server address is not valid");

  String token = body["token"] | "";
  if (token.isEmpty() && url == settings_.serverUrl) token = settings_.token;
  if (!isValidToken(token.c_str())) return sendError(400, "Type the token of this button");

  settings_.serverUrl = url;
  settings_.token = token;
  store_.saveServer(url, token);
  client_.configure(url, token);
  app_.restart();
  sendOk();
}

void DeviceController::scanNetworks() {
  JsonDocument networks;
  network_.scanNetworks(networks.to<JsonArray>());
  sendJson(200, networks);
}

void DeviceController::saveWifi() {
  JsonDocument body;
  if (!readBody(body)) return;

  String ssid = body["ssid"] | "";
  if (ssid.isEmpty()) return sendError(400, "SSID is required");

  store_.saveWifi(ssid, body["password"] | "");
  sendOk();
  rebootAt_ = millis() + REBOOT_DELAY_MS;
}

void DeviceController::notFound() {
  if (network_.setupPortalActive() && !server_.uri().startsWith("/api/")) {
    server_.sendHeader("Location", "http://" + network_.ipAddress() + "/");
    server_.send(302);
    return;
  }
  sendError(404, "Not found");
}

bool DeviceController::readBody(JsonDocument &body) {
  if (deserializeJson(body, server_.arg("plain")) == DeserializationError::Ok) return true;
  sendError(400, "Invalid JSON body");
  return false;
}

void DeviceController::sendJson(int code, const JsonDocument &doc) {
  String payload;
  serializeJson(doc, payload);
  server_.send(code, CONTENT_JSON, payload);
}

void DeviceController::sendError(int code, const char *message) {
  JsonDocument doc;
  doc["error"] = message;
  sendJson(code, doc);
}

void DeviceController::sendOk() {
  JsonDocument doc;
  doc["ok"] = true;
  sendJson(200, doc);
}
