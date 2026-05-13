# esp8266-esp01-led

Grow light controller for ESP8266 (ESP-07). Provides a web UI to manually toggle a relay and configure a daily on/off schedule, with a runtime hours counter.

## Building

WiFi credentials are supplied via environment variables and injected at compile time — they are never stored in source code.

```bash
export WIFI_SSID="YourNetwork"
export WIFI_PASSWORD="YourPassword"
pio run
```

## Flashing

```bash
pio run --target upload
```

## Notes

- Settings (schedule, runtime counter) are stored in RAM only and reset to defaults on every boot.
- Relay pin: GPIO0.
