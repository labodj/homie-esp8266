# Homie for ESP8266 / ESP32

Build an MQTT device with the Arduino framework, connect it to Wi-Fi and
publish its properties using the Homie convention. This is the maintained
fork used by Labo Smart Home.

[Build your first device](quickstart/getting-started.md){ .md-button .md-button--primary }
[Set up Wi-Fi and MQTT](advanced-usage/ui-bundle.md){ .md-button }

## Choose a convention

The library uses Homie `3.0.1` by default. To advertise Homie `4.0.0` or
`5.0`, [select the convention at build time](others/homie-v4-v5-compatibility.md).
The library version and the MQTT convention are independent.

## Work with your device

- [PlatformIO and PioArduino](quickstart/platformio-pioarduino.md) — choose a board profile.
- [C++ API reference](others/cpp-api-reference.md) — define nodes, properties and handlers.
- [Homie v5 runtime extension](others/homie-v5-runtime-extension.md) — find diagnostics and OTA topics.
- [Troubleshooting](others/troubleshooting.md) — check connection, discovery and configuration issues.
