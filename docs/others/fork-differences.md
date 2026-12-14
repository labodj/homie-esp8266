# Maintained fork differences

This repository is a maintained fork of upstream `homieiot/homie-esp8266`. The
baseline used for the current fork line is upstream commit
`ba452eae5e23d01463568756465be07f8dc3bfce` from 2023-07-24.

The compatibility rule is conservative: existing sketches and configuration
files should keep working unless a consumer explicitly enables a new
compile-time option. Fork-only behavior is documented here so consumers can
distinguish intentional maintenance work from upstream Homie behavior.

## Compatibility policy

The fork keeps the Homie 3.0.1 MQTT contract and the public sketch API intact.
Changes are additive where possible:

- SPIFFS remains the default filesystem.
- LittleFS is opt-in with `HOMIE_USE_LITTLEFS=1`.
- SPIFFS-to-LittleFS migration is a temporary OTA build option and is disabled
  by default.
- Homie `4.0.0` MQTT discovery is opt-in with `HOMIE_CONVENTION_VERSION=4`;
  Homie `3.0.1` remains the default advertised convention.
- Homie `5.0` MQTT discovery is opt-in with `HOMIE_CONVENTION_VERSION=5` and
  uses the v5 `$description` model instead of changing the default runtime.
- Queue-size overrides keep the upstream-sized default queues.
- Homie topic IDs are now validated strictly because invalid IDs create
  non-compliant MQTT topics in every convention mode.
- `setRetained()` and `overwriteSetter()` remain available for source
  compatibility, but Homie publishing follows the advertised property metadata
  and never mirrors device values onto command topics.

## Platform and dependency maintenance

The fork is maintained primarily for PlatformIO consumers, including ESP32
projects that track current Arduino cores through PioArduino:

```ini
platform = https://github.com/pioarduino/platform-espressif32/releases/download/stable/platform-espressif32.zip
board = esp32dev
framework = arduino
lib_compat_mode = strict
lib_deps =
  labodj/homie-v5 @ ^4.1.8
```

Dependency metadata has been updated so PlatformIO can resolve ESP8266 and ESP32
builds with strict library compatibility. The package pins
`bertmelis/espMqttClient` to an exact post-1.7.3 commit, including its long-topic
parser fix, so CI and production builds do not silently move to another MQTT
implementation. It directly uses the maintained ESP32Async transports.

The migration changes advanced APIs: `Homie.getMqttClient()` now returns
`espMqttClientAsync`, disconnect reasons use
`espMqttClientTypes::DisconnectReason`, and raw MQTT observers should register
once with `Homie.setMqttMessageHandler()` before setup. The asynchronous client
does not support MQTT TLS, so `mqtt.ssl=true` is rejected instead of being
silently ignored.

These are the breaking changes behind the `4.0.0` major version. Applications
that only use Homie nodes and properties need no source changes; applications
that access the MQTT client directly must adopt the types and callback API
above, and TLS configurations must remain on a `3.x` release or move TLS outside
the asynchronous client.

## Network and MQTT recovery

The normal-mode boot flow still follows upstream Homie, but connection recovery
is more defensive:

- Wi-Fi and MQTT reconnection use explicit backoff timers.
- Missed Wi-Fi and MQTT callbacks are reconciled against the current client
  state from `Homie.loop()`.
- Stalled Wi-Fi and MQTT connection attempts are forced into a clean retry.
- If the device cannot return to full `MQTT_READY` state within the recovery
  window, it schedules a reboot to recover the networking stack.

This avoids relying exclusively on asynchronous network callbacks, which can be
missed or delayed on newer ESP32/ESP8266 Arduino core combinations.

## Async callback dispatch

Several events that upstream handled directly from asynchronous callbacks are
now queued and dispatched from the main `Homie.loop()` flow:

- Wi-Fi connected/disconnected
- MQTT connected/disconnected
- MQTT publish acknowledgements
- non-OTA inbound MQTT messages
- OTA started/progress/success/failure notifications

The purpose is to keep user callbacks, Homie event handlers, and most MQTT input
processing on one predictable execution path. This reduces races between async
network callbacks and sketch code.

On ESP32, Homie also serializes whole AsyncTCP callbacks with its foreground
MQTT pump. The upstream client releases its own mutex while invoking application
callbacks, even though their payload still refers to the shared receive buffer.
Protecting only the OTA writer therefore cannot prevent corruption or reordered
fragments. The internal adapter forwards to the original upstream callbacks,
including connection, data, disconnection and poll; it does not fork the client.
The pump skips a busy turn and retries on the next Homie loop, preserving fast
publishes without waiting for the periodic TCP poll. Connection setup waits its
turn, and recursive worker calls from callbacks are rejected. ESP8266 retains
the upstream cooperative client. Actual device latency still requires hardware
measurement; serialization does not promise that a long-running callback is free.

## MQTT queue tuning and diagnostics

The fork exposes queue sizing and allocation flags for unusual MQTT bursts:

```ini
build_flags =
  -D HOMIE_PENDING_MQTT_ACK_QUEUE_SIZE=64
  -D HOMIE_PENDING_MQTT_MESSAGE_QUEUE_SIZE=32
  -D HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED=1
```

Defaults:

```ini
build_flags =
  -D HOMIE_PENDING_MQTT_ACK_QUEUE_SIZE=32
  -D HOMIE_PENDING_MQTT_MESSAGE_QUEUE_SIZE=16
  -D HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED=0
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_TOPIC_LENGTH=192
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH=4096
  -D HOMIE_PENDING_MQTT_MESSAGE_MAX_TOPIC_LEVELS=12
```

Use larger queues only when production devices log queue-full warnings under
expected traffic. Queue drops are also published as retained Homie statistics:

- `$stats/mqttackdropped`
- `$stats/mqttinbounddropped`

Those counters are cumulative for the current boot and are intended for fleet
monitoring.

`HOMIE_PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH` bounds each ordinary inbound
payload before heap allocation, including configuration updates, broadcasts and
property commands. The default is 4096 bytes in dynamic mode and 512 bytes in
preallocated mode. Increase it explicitly if a legitimate configuration patch
needs more space. Oversize payloads are discarded and counted, not truncated.
The dynamic assembly buffer is reused and retains at most the limit plus one
terminating byte; queued messages have separate bounded storage. OTA firmware
bypasses this buffer and continues to stream without this size restriction.

The confirmation of the `sleeping` publication is latched separately from the
best-effort ACK event queue. A full event queue can drop a user notification,
but cannot strand the sleep handshake. On ESP32, publication and packet-ID
registration are serialized with MQTT callbacks so an immediate PUBACK cannot
arrive before the ID is recorded. Disconnect clears the tracked request.

When `HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED=1`, queued inbound MQTT messages
use fixed-size slot storage. This removes per-message heap allocation from the
async MQTT callback path at the cost of reserved RAM and explicit topic/payload
size limits.

## OTA hardening

MQTT OTA handling is more robust for QoS 1 delivery and disconnect scenarios:

- duplicate retransmissions of an already flashed payload are ignored safely.
- overlapping retransmitted chunks are trimmed before writing to flash.
- out-of-sequence chunks fail explicitly.
- MQTT disconnect during OTA aborts the update and requires a retry.

The OTA helper script was also modernized, but the MQTT OTA topic contract is
kept compatible with Homie 3.0.1.

## Filesystem selection and migration

SPIFFS remains the default so existing devices can read their configuration.
The ESP8266 core deprecates SPIFFS. Homie limits the diagnostic exception to
one reference to the original volume, shared by normal use and migration.
LittleFS-only builds omit that reference.

Select LittleFS with the following options:

```ini
board_build.filesystem = littlefs
build_flags =
  -D HOMIE_USE_LITTLEFS=1
```

To migrate an existing SPIFFS configuration, use these options for one
temporary OTA firmware build:

```ini
board_build.filesystem = littlefs
build_flags =
  -D HOMIE_USE_LITTLEFS=1
  -D HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS=1
```

Before the first migration boot, keep a separate backup of the configuration,
credentials and any custom files. SPIFFS and LittleFS share a partition:
interruption after formatting can require restoring this backup.

If LittleFS cannot mount, the migration build reads and validates the entire
SPIFFS `/homie/config.json`, trying `/homie/config.bak` if necessary. It leaves
SPIFFS untouched if neither file is usable. With a valid configuration in RAM,
it formats LittleFS and verifies the restored bytes before reporting success.
It also copies a complete, small `/homie/NEXTMODE` if present. Other files,
including a custom UI, are omitted. The firmware already includes a setup page.
For a custom deployment see [filesystem image recovery](../advanced-usage/ui-bundle.md#filesystem-image-recovery).

After one successful boot with the migration firmware, OTA a normal LittleFS
firmware without `HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS`. That removes the SPIFFS
reader and migration code from the production image.

## Public API extensions

`PropertyInterface::setRetained()` controls whether an advertised property is
retained. That advertised property flag is also the effective MQTT retain flag
used by property publishes.

`SendingPromise::setRetained()` and `SendingPromise::overwriteSetter()` are kept
for older sketches that already call them. `send()` ignores contradictory retain
overrides and ignores `overwriteSetter(true)` because Homie command topics are
reserved for controllers.

## Homie v4 compatibility

The fork can advertise Homie `4.0.0` metadata when built with:

```ini
build_flags =
  -D HOMIE_CONVENTION_VERSION=4
```

This is intentionally compile-time only, so deployed Homie `3.0.1` devices and
their consumers do not change behavior accidentally. In v4 mode the device:

- publishes `$homie` as `4.0.0`
- publishes the mandatory `$extensions` attribute
- declares `org.homie.legacy-firmware:0.1.1:[4.x]`
- declares `org.homie.legacy-stats:0.1.1:[4.x]`
- keeps the existing legacy firmware, local IP, MAC and stats topics

Homie v4 requires property `$name` and `$datatype`. Older sketches did not
always set those fields, so v4 mode publishes safe fallbacks during discovery:
the property id as `$name`, and `string` as `$datatype`. Invalid datatypes and
`enum`/`color` properties without the required format are also advertised as
`string`. Explicit metadata in the sketch always wins and is still recommended
for production firmware.

All convention modes abort boot for invalid MQTT roots, device IDs, firmware
names, node IDs or property IDs. Homie v4 mode also rejects range nodes because
the historical `$array` range metadata is not part of Homie v4 core discovery.

## Homie v5 compatibility

The fork can publish Homie `5.0` discovery metadata when built with:

```ini
build_flags =
  -D HOMIE_CONVENTION_VERSION=5
```

In v5 mode the device:

- publishes under `<domain>/5/<device-id>`
- publishes retained `$state` and `$description` topics
- places device, node and property metadata in `$description`
- uses `node-<index>` for range nodes instead of the legacy `node_<index>`
- ignores retained `/set` commands because Homie v5 command messages must be
  non-retained
- publishes non-retained property values with QoS 0, as required by Homie v5
- can validate property publishes and `/set` command payloads against the
  advertised datatype and format when `HOMIE_STRICT_PROPERTY_VALIDATION=1`
- adds `mqtt.effective_base_topic` to the advertised safe config so diagnostics
  show the real v5 runtime root while the saved `mqtt.base_topic` remains stable

The historical OTA, configuration, firmware and stats topics remain available as
the declared extension `io.github.labodj.esp-runtime`. This keeps existing
operational tooling usable while keeping Homie v5 core discovery strictly
separated from fork-specific runtime topics.

## Statistics

The fork publishes the standard Homie statistics plus these retained topics:

- `$stats/freeheap`: current free heap in bytes
- `$stats/uptimewifi`: seconds since Wi-Fi connectivity was established
- `$stats/uptimemqtt`: seconds since MQTT connectivity was established
- `$stats/mqttackdropped`: cumulative MQTT publish acknowledgement queue drops
- `$stats/mqttinbounddropped`: cumulative deferred inbound MQTT queue drops

## Documentation status

Some legacy pages still intentionally preserve upstream wording for historical
API behavior. When a behavior is fork-specific, prefer this page, the
PlatformIO/PioArduino quickstart, the compiler-flags page, and the
implementation specifics page in this repository.
