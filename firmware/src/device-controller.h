#pragma once

#include <ArduinoJson.h>
#include <WebServer.h>

#include "button-app.h"
#include "farm-client.h"
#include "network-manager.h"
#include "settings-store.h"

class DeviceController {
 public:
  DeviceController(Settings &settings, SettingsStore &store, FarmClient &client, ButtonApp &app, NetworkManager &network);
  void begin();
  void loop();

 private:
  void serveUi();
  void getDevice();
  void saveServer();
  void scanNetworks();
  void saveWifi();
  void notFound();

  bool readBody(JsonDocument &body);
  void sendJson(int code, const JsonDocument &doc);
  void sendError(int code, const char *message);
  void sendOk();

  Settings &settings_;
  SettingsStore &store_;
  FarmClient &client_;
  ButtonApp &app_;
  NetworkManager &network_;
  WebServer server_;
  uint32_t rebootAt_ = 0;
};
