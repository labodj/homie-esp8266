# Limitations and known issues

## SSL support

The asynchronous `espMqttClient` backend does not support MQTT TLS. Builds with
`ASYNC_TCP_SSL_ENABLED=1` and runtime configurations with `mqtt.ssl=true` are
rejected explicitly.

## ADC readings

[A known ESP8266 Arduino issue](https://github.com/esp8266/Arduino/issues/1634)
can make Wi-Fi disconnect when `analogRead()` is polled too frequently. As a
workaround, poll the ADC no more than once every 3 ms.

## Wi-Fi connection

To review a saved SSID or password, reopen configuration mode using the setup
trigger. With the default timings, hold it for 5 seconds and release before
15 seconds. Connect to the setup hotspot, test the credentials and save.
The form keeps the existing device ID and unchanged settings. See the
[setup page guide](../advanced-usage/ui-bundle.md) for the hotspot address
and the software trigger.
