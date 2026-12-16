# Getting started

You can compile the first sketch before connecting a board. For the on-board
setup steps you need an ESP32 or ESP8266, Wi-Fi and an MQTT broker reachable
from the board.

## Create a PlatformIO project

In an empty directory, create `platformio.ini`. Copy the complete environment
for your board from [PlatformIO / PioArduino](platformio-pioarduino.md).
That page contains the maintained registry dependency, partition layout and
build flags. The ESP32 example targets a 4 MiB ESP32 DevKit.

Create a `src` directory and save the following sketch as `src/main.cpp`.

## Bare minimum sketch

```c++
#include <Homie.h>

void setup() {
  Serial.begin(115200);
  Serial << endl << endl;

  // The underscore is not a typo. See Magic bytes.
  Homie_setFirmware("bare-minimum", "1.0.0");
  Homie.setup();
}

void loop() {
  Homie.loop();
}
```

From the directory containing `platformio.ini`, run `platformio run`.
Look for `SUCCESS`. To try it on the board, connect it via USB, identify the
port with `platformio device list`, then run `platformio run --target upload --upload-port PORT`
with that port. Open the serial monitor at 115200 baud.

!!! tip "LED"
    ![Solid LED](../assets/led_solid.webp)
    If you upload this sketch, you will notice the LED on the board will light
    on. This is because you are in `configuration` mode.

Homie for ESP8266 has 3 modes of operation:

1. By default, the `configuration` mode is the initial one. It spawns an AP and
   an HTTP web server exposing a JSON API. Connect to that AP to list available
   Wi-Fi networks and send the configuration, such as the Wi-Fi SSID, Wi-Fi
   password and settings. Once the device receives the credentials, it boots
   into `normal` mode.

2. The `normal` mode is the mode the device will be in most of the time. It
   connects to Wi-Fi and MQTT, sends initial information to the Homie server,
   like the local IP and the version of the firmware currently running, and
   subscribes to the needed MQTT topics. It automatically reconnects to Wi-Fi
   and MQTT when the connection is lost. It also handles OTA. The device can
   return to `configuration` mode in different ways, including a button press or
   a custom function. See [Resetting](../advanced-usage/resetting.md).

3. The `standalone` mode. See
   [Standalone mode](../advanced-usage/standalone-mode.md).

!!! warning
    **As a rule of thumb, avoid blocking the device for more than 50 ms at a
    time.** Longer blocking work can cause unexpected behavior.

## Connecting to the AP and configuring the device

Homie for ESP8266 has spawned an AP named `Homie-xxxxxxxxxxxx`, like
`Homie-c631f278df44`. Connect to it.

!!! tip "Hardware device ID"
    This `c631f278df44` ID is unique to each device, and you cannot change it
    (it is the MAC address of the station mode). If you flash a new
    sketch, this ID won't change.

Once connected, the web server is available at `http://192.168.123.1`. Every
domain name is resolved by the built-in DNS server to this address. You can then
configure the device using the built-in
[setup page](../advanced-usage/ui-bundle.md) or the
[HTTP JSON API](../configuration/http-json-api.md). The setup page works offline
without uploading any additional files. When the device receives its
configuration, it reboots into `normal` mode and closes the hotspot and web server.

## Understanding what happens in `normal` mode

### Visual codes

When the device boots in `normal` mode, it will start blinking:

!!! tip "LED"
    ![Slowly blinking LED](../assets/led_wifi.webp)
    Slowly when connecting to the Wi-Fi

!!! tip "LED"
    ![Fast blinking LED](../assets/led_mqtt.webp)
    Faster when connecting to the MQTT broker

This way, you can have quick feedback on what is going on. If both connections
are established, the LED will stay off. The device will also blink during
automatic reconnection if the Wi-Fi or MQTT broker connection is lost.

### Under the hood

Although the sketch looks small, Homie for ESP8266 is already handling several
runtime tasks:

- It automatically connects to the Wi-Fi and MQTT broker, removing the network
  boilerplate from your sketch.
- It exposes the Homie device on MQTT, as `<base topic>/<device ID>`, for
  example `homie/c631f278df44`.
- It subscribes to the special OTA and configuration topics, automatically
  flashing a sketch if available or updating the configuration.
- It checks for the configured reset trigger on the board to return to
  `configuration` mode.

## Creating a useful sketch

Now that we understand how Homie for ESP8266 works, let's create a useful
sketch. We want to create a smart light.

[![GitHub logo](../assets/github.webp) LightOnOff.ino](https://github.com/labodj/homie-esp8266/blob/develop/examples/LightOnOff/LightOnOff.ino)

Alright, step by step:

1. We create a node with an ID of `light`, a name of `Light`, and a type of
   `switch` with `HomieNode lightNode("light", "Light", "switch")`.
2. `Homie_setFirmware("awesome-relay", firmwareVersion)` identifies the firmware.
3. The sketch advertises `on` as a settable boolean. Its handler accepts the
   strings `"true"` and `"false"` and sets the relay pin high or low.
4. `lightNode.setProperty("on").send(value)` publishes the accepted value,
   so switching off also updates the state seen by MQTT clients.

In about thirty lines of code, we have created a smart light without hard-coded
credentials, with automatic reconnection in case of network failure, and with
OTA support.

## Creating a sensor node

In the previous example sketch, we were reacting to property changes. But what
if we want, for example, to send a temperature every 5 minutes? We could do this
in the Arduino `loop()` function. But then, we would have to check if we are in
`normal` mode, and we would have to ensure the network connection is up before
being able to send anything.

Homie for ESP8266 provides a dedicated hook for that.

[![GitHub logo](../assets/github.webp) TemperatureSensor.ino](https://github.com/labodj/homie-esp8266/blob/develop/examples/TemperatureSensor/TemperatureSensor.ino)

The sketch registers `Homie.setLoopFunction(loopHandler)`. In normal mode
the handler checks elapsed time and publishes a simulated 22 °C on
`temperature/degrees` about every five minutes, starting with the first reading.

Now that you understand the basic usage of Homie for ESP8266, you can head on to
the next pages to learn about more powerful features like input handlers, the
event system and custom settings.

## Legacy Arduino IDE installation

This section is kept only as upstream legacy guidance. It is not the recommended
installation path for this fork, and its dependency list may not match the
maintained PlatformIO path.

There is a YouTube video with instructions:

[![YouTube logo](../assets/youtube.webp) How to install Homie libraries on Arduino IDE](https://www.youtube.com/watch?v=bH3KfFfYUvg)

1. Download an upstream release archive compatible with your target environment

2. Load the `.zip` with **Sketch → Include Library → Add .ZIP Library**

Upstream Homie for ESP8266 has 5 dependencies:

- [ArduinoJson](https://github.com/bblanchon/ArduinoJson) >= 5.0.8
- [Bounce2](https://github.com/thomasfredericks/Bounce2)
- [ESPAsyncTCP](https://github.com/me-no-dev/ESPAsyncTCP) >=
  [c8ed544](https://github.com/me-no-dev/ESPAsyncTCP)
- [AsyncMqttClient](https://github.com/marvinroger/async-mqtt-client)
- [ESPAsyncWebServer](https://github.com/me-no-dev/ESPAsyncWebServer)

Some of them are available through the Arduino IDE, with **Sketch → Include
Library → Manage Libraries**. For the others, install it by downloading the
`.zip` on GitHub.

That list describes the original upstream release. The maintained PlatformIO
package replaces AsyncMqttClient with
[espMqttClient](https://github.com/bertmelis/espMqttClient) and resolves its
current ESP32Async transport dependencies automatically. PlatformIO is the
supported installation path for this fork.
