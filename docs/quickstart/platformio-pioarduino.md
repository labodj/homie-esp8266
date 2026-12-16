# PlatformIO / PioArduino

The maintained installation path for this fork is the `labodj/homie-v5`
PlatformIO Registry package. For ESP32 projects that track current Arduino
cores, use the PioArduino platform package:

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

On 4 MiB ESP32 boards, `min_spiffs.csv` provides two 1.875 MiB application
slots for OTA and a 128 KiB filesystem. Applications with additional features can outgrow the
default 1.25 MiB slot. CI tests the official PlatformIO ESP32 9.0.0 platform with Arduino 4.
It also covers Arduino 3 on platform 8.0.0 and Arduino 2 on platform 7.1.3.
Choose the partition layout before the first USB flash: a firmware-only OTA
update does not replace an existing partition table.

If you switch between the official ESP32 platform and PioArduino, the two
framework packages can collide in the shared PlatformIO directory. A missing
`FRAMEWORK_DIR` during the PioArduino build is one symptom. To test PioArduino
with a separate package directory, run the following from the project root in
a POSIX shell. The first build downloads its own toolchain.

```bash
PLATFORMIO_CORE_DIR="$HOME/.platformio-pioarduino" pio run -e esp32dev
```

For unreleased changes, use the git URL dependency and pin it to a commit SHA
instead of tracking the branch.

ESP8266 projects should keep the ESP8266 PlatformIO platform:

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

`lib_compat_mode = strict` is recommended because the async networking
dependencies are platform-specific. Without strict compatibility, PlatformIO may
try to compile ESP32 or RP2040 async TCP dependencies for ESP8266 builds, or the
other way around.

The library package pins `bertmelis/espMqttClient` to an exact post-1.7.3 commit
instead of a moving tag. This keeps CI and developer builds repeatable, includes
the long-topic parser fix and directly resolves the maintained ESP32Async TCP
packages. `EMC_ALLOW_NOT_CONNECTED_PUBLISH=0` keeps disconnected publishes from
entering the client's offline outbox.

The asynchronous client does not support MQTT TLS. Do not set
`ASYNC_TCP_SSL_ENABLED`; configurations with `mqtt.ssl=true` are rejected.

SPIFFS remains the default storage backend for compatibility with existing
devices. To build and upload LittleFS images, configure both PlatformIO and
Homie:

```ini
board_build.filesystem = littlefs
build_flags =
  -D HOMIE_USE_LITTLEFS=1
```

Back up each provisioned device's configuration and custom files. OTA a temporary
build with `-D HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS=1`. Once the device returns with
its original ID and settings, OTA the normal LittleFS-only build. The firmware
includes the setup page. No filesystem upload is needed.

See [Maintained fork differences](../others/fork-differences.md) for the full
compatibility policy and the exact fork-only behavior.
