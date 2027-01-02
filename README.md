# Print Button

M5Stack AtomS3 Lite firmware with a 128x32 SSD1306 display. It shows the state of one printer from OrionFarm, and it clears the bed with a hold of 1 second.

The server sends the LED, the two text lines and the permitted press. The firmware has three states of its own, all with a cyan LED:

| Display | LED | Meaning |
| --- | --- | --- |
| `Setup` | Pulse | No Wi-Fi network, server address or token, or the server refused the token. Line 2 shows the hotspot or the IP address. |
| `No Wi-Fi` | Fast | The network does not answer. Line 2 shows the hotspot, which starts after 20 s. |
| `No server` | Slow | No reply yet, or 3 failed calls. Line 2 shows the reason. |

Pictures of all states: [docs/screens](docs/screens).

## Wiring

The display uses the Grove port: SDA on G2, SCL on G1. Other pins: `OLED_SDA_PIN` and `OLED_SCL_PIN` in `secrets.ini`.

## Build and test

```sh
cp firmware/secrets.ini.example firmware/secrets.ini   # optional defaults
mise run build
mise run test
mise run screens                                        # writes docs/screens
mise run flash                                          # PORT=/dev/cu.usbserial-xxx mise run flash
```

## Setup

1. Connect to the hotspot `printbutton-xxxxxx` and select the Wi-Fi network.
2. Open the IP address that the display shows.
3. Type the server address and the token of the button.

A different server address always needs the token again.

## Test server

```sh
mise run fake-server -- -listen 0.0.0.0:8099 -token test-token
curl -X POST -H 'Authorization: Bearer test-token' http://127.0.0.1:8099/fake/state/printing
curl -X POST -H 'Authorization: Bearer test-token' http://127.0.0.1:8099/fake/identify
```

The firmware accepts `http://` only for the host in the build setting `PLAIN_HTTP_HOST`.

## UI development

```sh
DEVICE_URL=http://<button-ip> mise run ui:dev
```
