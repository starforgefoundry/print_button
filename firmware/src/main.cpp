#include <Arduino.h>

#include "button-app.h"
#include "device-controller.h"
#include "farm-client.h"
#include "network-manager.h"
#include "panel.h"
#include "settings-store.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {
SettingsStore store;
Settings settings;
ButtonApp app;
Panel panel(app);
FarmClient client;
NetworkManager network;
DeviceController controller(settings, store, client, app, network);

Link currentLink() {
  if (!network.hasCredentials()) return Link::SETUP;
  if (!network.connected()) return Link::NO_WIFI;
  return client.configured() ? Link::ONLINE : Link::SETUP;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  settings = store.load();
  client.configure(settings.serverUrl, settings.token);
  network.begin(settings);
  panel.begin();
  controller.begin();
}

void loop() {
  network.loop();
  controller.loop();
  app.setLink(currentLink(), (network.connected() ? network.ipAddress() : network.hostname()).c_str());
  if (const auto call = app.nextCall(millis())) {
    const Reply reply = client.send(*call);
    app.onReply(millis(), *call, reply);
  }
  delay(1);
}
