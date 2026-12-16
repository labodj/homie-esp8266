<h1 align="center">Homie for ESP8266 and ESP32</h1>

<p align="center">
  <a href="https://homieiot.github.io/">
    <img width="147" height="45" alt="Works with MQTT Homie" src="https://homieiot.github.io/img/works-with-homie.svg">
  </a>
</p>

<p align="center">
  <a href="https://github.com/labodj/homie-esp8266/actions/workflows/ci.yml">
    <img alt="CI" src="https://github.com/labodj/homie-esp8266/actions/workflows/ci.yml/badge.svg?branch=develop">
  </a>
  <a href="https://github.com/labodj/homie-esp8266/releases/latest">
    <img alt="Latest Release" src="https://img.shields.io/github/v/release/labodj/homie-esp8266?display_name=tag&amp;sort=semver">
  </a>
  <a href="https://github.com/labodj/homie-esp8266/blob/develop/LICENSE">
    <img alt="License" src="https://img.shields.io/github/license/labodj/homie-esp8266.svg">
  </a>
</p>

**Give your ESP8266 or ESP32 a way to describe its sensors and switches.**
A light switch can tell an app its name, whether it is on and where to send
a command.

The library handles the network connection and publishes those descriptions over
MQTT using the [Homie convention](https://github.com/homieiot/convention).
Your sketch decides what happens when a command arrives.

**[Set up PlatformIO](#using-with-platformio)** ·
[Build a light switch](#build-your-first-sketch) ·
[Browse the documentation](#documentation)

![Homie for ESP8266 and ESP32][banner]

## Download

Install `labodj/homie-v5` from the PlatformIO Registry. The library defaults
to Homie 3. To use Homie 4 or 5, add the matching line to `build_flags` in
your project's `platformio.ini`.

| Build setting | Convention advertised | Default device topic |
| --- | --- | --- |
| Default | Homie 3.0.1 | `homie/<device-id>` |
| `-D HOMIE_CONVENTION_VERSION=4` | Homie 4.0.0 | `homie/<device-id>` |
| `-D HOMIE_CONVENTION_VERSION=5` | Homie 5.0 | `homie/5/<device-id>` |

Use the `develop` branch only when testing unreleased changes.

## Using with PlatformIO

Install [PlatformIO IDE](https://platformio.org/platformio-ide) and choose
**PlatformIO Home → New Project**. Select your board and the Arduino framework.
Open the project's `platformio.ini` and use the matching environment below.

### Maintained fork

Add `labodj/homie-v5` to your project with the
[lib_deps](https://docs.platformio.org/en/latest/projectconf/sections/env/options/library/lib_deps.html)
option in `platformio.ini`.

For ESP32 projects that use PioArduino:

```ini
[env:esp32dev]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/stable/platform-espressif32.zip
board = esp32dev
board_build.partitions = min_spiffs.csv
framework = arduino
lib_compat_mode = strict
build_flags =
  -D EMC_ALLOW_NOT_CONNECTED_PUBLISH=0
lib_deps =
  labodj/homie-v5 @ ^4.2.0
```

This example uses the 4 MiB ESP32 DevKit layout with two application slots for OTA.
Choose the layout for your board before its first USB flash. The
[board setup guide][docs-platformio-pioarduino] explains the options.

For ESP8266 projects, keep the ESP8266 PlatformIO platform:

```ini
[env:nodemcuv2]
platform = espressif8266
board = nodemcuv2
framework = arduino
lib_compat_mode = strict
build_flags =
  -D PIO_FRAMEWORK_ARDUINO_LWIP2_LOW_MEMORY
  -D EMC_ALLOW_NOT_CONNECTED_PUBLISH=0
lib_deps =
  labodj/homie-v5 @ ^4.2.0
```

`PIO_FRAMEWORK_ARDUINO_LWIP2_LOW_MEMORY` is useful for reliable OTA behavior on
ESP8266 builds. It is not part of the maintained ESP32 path.

### Build your first sketch

Copy the [light switch sketch](https://github.com/labodj/homie-esp8266/blob/develop/examples/LightOnOff/LightOnOff.ino)
into the new project's `src/main.cpp`. From the project directory, build for the
board selected above:

```bash
platformio run -e esp32dev
```

For the ESP8266 example use `platformio run -e nodemcuv2`. A successful build
writes `firmware.bin` under `.pio/build/<environment>/`. Before uploading,
check that the sketch's relay pin matches your board. On first boot, follow the
[setup portal guide](https://labodj.github.io/homie-esp8266/advanced-usage/ui-bundle/)
to enter the Wi-Fi and MQTT settings. On the broker, look for a fresh `ready`
on the device's `$state` topic under the root in the table above.

### MQTT backend

If you need unreleased changes, use a git dependency and pin a commit SHA
instead of the branch name in `lib_deps`.

The PlatformIO package pins `bertmelis/espMqttClient` to an exact commit so
dependency resolution is repeatable and includes the post-1.7.3 long-topic
parser fix. The client directly supports the maintained ESP32Async transports
used by current ESP8266 and ESP32 Arduino toolchains.

`EMC_ALLOW_NOT_CONNECTED_PUBLISH=0` preserves Homie's previous contract: a
publish attempted while disconnected fails instead of entering the MQTT
client's offline outbox. The asynchronous client does not support MQTT TLS;
configurations with `mqtt.ssl=true` are rejected explicitly.

## Documentation

Fork documentation is published at the [maintained fork site][docs-site].

Key pages:

- [Getting started][docs-getting-started]
- [PlatformIO / PioArduino setup][docs-platformio-pioarduino]
- [JSON configuration file][docs-json-config]
- [HTTP JSON API][docs-http-api]
- [OTA over MQTT][docs-ota]
- [Maintained fork differences][docs-fork-differences]
- [Implementation specifics][docs-implementation-specifics]
- [Homie v5 runtime extension][docs-v5-runtime-extension]

The generated site reflects the maintained fork. When a fork-specific page
differs from upstream, prefer the fork site and the documents tracked in this
repository.

## Recovery Policy

The normal-mode flow stays close to upstream Homie, but reconnect handling is
stricter on this fork:

- Wi-Fi and MQTT reconnect attempts are driven by explicit backoff timers
  instead of relying on the network stack alone.
- Missed Wi-Fi or MQTT disconnect/connect callbacks are reconciled against the
  current client state, so the internal Homie state can self-heal.
- A Wi-Fi or MQTT connect attempt that stays pending for more than 30 seconds is
  treated as stuck and restarted from a clean state.
- If the device cannot get back to full `MQTT_READY` state for 15 minutes, it
  schedules a reboot to recover the network stack.

These values are defined in [src/Homie/Constants.hpp][source-constants].

## Compile-time tuning

This fork exposes a small number of internal queue sizes as build-time overrides
for advanced consumers that need to absorb larger MQTT bursts during startup or
reconnect.

The queue overrides are:

```ini
build_flags =
  -D HOMIE_PENDING_MQTT_ACK_QUEUE_SIZE=64
  -D HOMIE_PENDING_MQTT_MESSAGE_QUEUE_SIZE=32
  -D HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED=1
```

The defaults are already compiled in. They are shown here for reference:

```ini
build_flags =
  -D HOMIE_PENDING_MQTT_ACK_QUEUE_SIZE=32
  -D HOMIE_PENDING_MQTT_MESSAGE_QUEUE_SIZE=16
  -D HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED=0
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_TOPIC_LENGTH=192
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH=4096
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_TOPIC_LEVELS=12
```

The payload limit applies to ordinary inbound messages in both modes: 4096 bytes
by default in dynamic mode, 512 in preallocated mode. OTA firmware streams are
not subject to that limit. Oversize messages are rejected before allocation.

The ACK queue stores MQTT publish acknowledgement events before
`BootNormal::loop()` dispatches them. The message queue defers non-OTA MQTT
input from async callbacks into the main loop. Increase them only when the
device logs the related queue warning under expected traffic. Advanced consumers
with enough RAM can enable the preallocated message queue to avoid per-message
heap allocation in the async MQTT callback path; messages exceeding the
configured topic, payload or topic-level limits are rejected and counted as
inbound drops.

Storage defaults to SPIFFS for backward compatibility. LittleFS can be enabled
explicitly:

```ini
board_build.filesystem = littlefs
build_flags =
  -D HOMIE_USE_LITTLEFS=1
```

For already provisioned devices, build one temporary OTA migration firmware
with:

```ini
board_build.filesystem = littlefs
build_flags =
  -D HOMIE_USE_LITTLEFS=1
  -D HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS=1
```

Back up the device configuration and custom files before migration. The firmware
validates the SPIFFS configuration (or its backup), formats the shared
partition, then restores and verifies the configuration on LittleFS. The built-in
setup page is already in the firmware. After the device comes back online with
its usual ID, OTA the normal LittleFS build without the migration flag. See the
[migration guide](docs/others/fork-differences.md#filesystem-selection-and-migration).

Homie 3.0.1 remains the default advertised MQTT convention. In every convention
mode, device, node and property IDs, plus the firmware name, are checked before
boot continues; invalid topic IDs would produce MQTT topics that controllers
cannot reliably discover. Property payload correctness remains the sketch's
responsibility by default; enable `HOMIE_STRICT_PROPERTY_VALIDATION=1` when you
want the library to check payloads and formats at runtime.

To opt into Homie 4.0.0 discovery metadata, build with:

```ini
build_flags =
  -D HOMIE_CONVENTION_VERSION=4
```

The v4 mode publishes the mandatory `$extensions` topic and declares the
official legacy firmware and stats extensions so the existing `$fw`, `$mac`,
`$localip` and `$stats` topics remain documented by the Homie v4 ecosystem.
Device, node and property IDs must use lowercase letters, digits and hyphens.
Range nodes are not advertised in Homie v4 mode because Homie v4 has no core
range-node model. Older sketches that omitted property names or datatypes still
advertise through conservative fallbacks; invalid datatypes and `enum`/`color`
properties without the required format are advertised as `string`. Production
firmware should still set `setName()`, `setDatatype()` and `setFormat()`
explicitly where controller discovery depends on them.

To opt into Homie 5.0 discovery metadata, build with:

```ini
build_flags =
  -D HOMIE_CONVENTION_VERSION=5
```

Homie v5 mode publishes under `homie/5/<device-id>` by default and uses a
retained `$description` JSON document for discovery. The historical OTA,
configuration, firmware and statistics topics remain available as the declared
fork extension `io.github.labodj.esp-runtime`. Device, node and property IDs
must be valid Homie v5 IDs: lowercase letters, digits and hyphens. Non-retained
property publishes use QoS 0, and empty string property values are sent with the
single-byte NUL representation required by Homie v5.

## Features

- Automatic connection/reconnection to Wi-Fi/MQTT
- [JSON configuration file][docs-json-config] to configure the device
- [HTTP JSON API and Web UI][docs-http-api] to send configuration to the device
  and inspect device information
- [Custom settings][docs-custom-settings]
- [OTA over MQTT][docs-ota]
- [Magic bytes][docs-magic-bytes]
- [Example Arduino sketches][examples]

## Maintained Fork Notes

Ordinary firmware changes exercise eight profiles covering ESP8266, ESP-01,
ESP32, ESP32-C3, Arduino 2/3/4, LittleFS migration and Homie v5. Markdown-only
changes build the documentation. To check all 25 profiles, including ESP32-C6,
ESP32-S3 and the queue limits, open **Actions → CI → Run workflow** and select
the branch. Release tags always run the full matrix.

Some pages still preserve upstream wording for historical API behavior. For the
maintained fork path today, start from the PlatformIO Registry package described
above and the fork-specific pages linked from this README.

Fork-specific behavior covered by this repository includes:

- a maintained fork differences page with the upstream baseline and
  compatibility policy
- stricter Wi-Fi / MQTT recovery on ESP32 and ESP8266
- LittleFS opt-in builds and SPIFFS-to-LittleFS OTA migration
- deferred async MQTT/event dispatch and queue tuning flags
- ESP32-aware `$implementation` reporting (`esp32` on ESP32 builds, `esp8266` on
  ESP8266 builds)
- OTA delivery hardening for QoS 1 retransmits and MQTT disconnects
- opt-in Homie 4.0.0 convention advertisement with official legacy firmware and
  legacy stats extensions
- fork-specific statistics such as `$stats/uptimewifi`, `$stats/uptimemqtt`,
  `$stats/mqttackdropped` and `$stats/mqttinbounddropped`

[banner]:
  https://raw.githubusercontent.com/labodj/homie-esp8266/develop/banner.webp
[source-constants]:
  https://github.com/labodj/homie-esp8266/blob/develop/src/Homie/Constants.hpp
[docs-site]: https://labodj.github.io/homie-esp8266/
[docs-getting-started]:
  https://labodj.github.io/homie-esp8266/quickstart/getting-started/
[docs-platformio-pioarduino]:
  https://labodj.github.io/homie-esp8266/quickstart/platformio-pioarduino/
[docs-json-config]:
  https://labodj.github.io/homie-esp8266/configuration/json-configuration-file/
[docs-http-api]:
  https://labodj.github.io/homie-esp8266/configuration/http-json-api/
[docs-ota]:
  https://labodj.github.io/homie-esp8266/others/ota-configuration-updates/
[docs-fork-differences]:
  https://labodj.github.io/homie-esp8266/others/fork-differences/
[docs-implementation-specifics]:
  https://labodj.github.io/homie-esp8266/others/homie-implementation-specifics/
[docs-v5-runtime-extension]:
  https://labodj.github.io/homie-esp8266/others/homie-v5-runtime-extension/
[docs-custom-settings]:
  https://labodj.github.io/homie-esp8266/advanced-usage/custom-settings/
[docs-magic-bytes]:
  https://labodj.github.io/homie-esp8266/advanced-usage/magic-bytes/
[examples]: https://github.com/labodj/homie-esp8266/tree/develop/examples
