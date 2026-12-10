# PlatformIO ESP Template

Arduino template for ESP8266 and ESP32-C3 projects. Includes Wi-Fi setup, LittleFS storage, verified TLS, portal configuration, MQTT, and OTA updates.

## Project layout

- `src/main.cpp`: application startup and main loop.
- `my-esp-libraries/`: reusable device libraries.
- `data/`: files included in the LittleFS image.
- `scripts/`: build helpers and the OTA server uploader.
- `platformio.ini`: boards, dependencies, and build settings.

## Build and upload

Install PlatformIO Core and initialize the Git submodule if needed:

```sh
git submodule update --init --recursive
pio run -e esp8266
pio run -e esp8266 -t upload
pio device monitor -e esp8266
```

Use `esp32-c3` for ESP32-C3 boards. Serial monitoring uses 115200 baud. Configure board settings and debug logging in `platformio.ini`.

## Device configuration

Copy `device.example.json` to `data/provisioning/device.json` and fill in the device values:

```json
{
  "version": 2,
  "portalServer": "example.com/api",
  "deviceCode": "DEVICE-01",
  "deviceTypeId": "sensor",
  "deviceSecret": "replace-with-a-unique-random-secret",
  "wifi_ssid": "ProjectSetup-A1B2",
  "wifi_ap_password": "replace-with-a-random-AP-password"
}
```

All seven fields are required. `wifi_ssid` is the setup access point name and accepts 1–32 UTF-8 bytes. Generate a unique `wifi_ap_password` for each device with `python3 -c 'import secrets; print(secrets.token_hex(16))'`. The password accepts 8–63 printable ASCII characters. The JSON file must not exceed 4096 bytes. Device configuration is excluded from Git.

Keep trusted root certificates in the PEM block in `my-esp-libraries/CommonTLS/CommonTLSRoots.h`. The firmware uses these roots for HTTPS, MQTT, and OTA. The PEM includes the Let's Encrypt roots ISRG Root X1, ISRG Root X2, Root YE, and Root YR. Add any private roots used by your existing devices before building their update. [Let's Encrypt chains of trust](https://letsencrypt.org/certificates/)

To change CA, deploy firmware containing both roots by OTA before switching the server chain.

Upload the filesystem on first installation:

```sh
pio run -e esp8266 -t uploadfs
```

**`uploadfs` replaces the device filesystem.** Include all files to retain in `data/`. Boards without automatic reset require bootloader entry before each serial upload. Firmware-only uploads preserve filesystem data.

## Runtime behavior

`DeviceRuntime` provides the shared `begin()` and `loop()` calls. Application code can keep its own hardware setup, bundle and MQTT callbacks. [DeviceRuntime API](my-esp-libraries/DeviceRuntime/README.md)

Startup validates provisioning, connects Wi-Fi, synchronizes properties and MQTT in one conditional HTTPS GET, checks OTA, and connects MQTT. Missing or invalid provisioning stops initialization. LittleFS mount failures never trigger automatic formatting.

If stored Wi-Fi credentials fail during startup, the device opens a password-protected setup access point. It uses the AP password stored in provisioning. [DeviceSetupManager](my-esp-libraries/DeviceSetupManager/README.md) Later Wi-Fi reconnections are handled by the platform core.

MQTT endpoint, credentials, and topics come from the portal. The client automatically subscribes to `subscribe` and `all` topics. Application code selects its own `publish` topics.

`mqttManager.loop()` manages reconnects, backoff, keepalive, and deferred publications. The template loads the last valid bundle from LittleFS before Wi-Fi setup, refreshes every five minutes and schedules earlier refreshes after notifications or rejected credentials. Connection callbacks report transitions. `publishJson()` supports exact catalog topics and topic paths, with per-message QoS 0/1 and configurable payload limits. Its bounded RAM queue defers callback publications and coalesces retained state updates. Intentional HTTPS maintenance uses `disconnect()` followed by `resume()`; it does not leave auto-reconnection disabled. See [MQTTManager](my-esp-libraries/MQTTManager/README.md) for limits, queue semantics, and structured errors.

OTA checks run at startup and follow the `ScheduleManager` rule passed to `DeviceRuntime`. The default check is at 03:00 local time with a 15-minute window. The rule uses minute, hour, day of month, month and day of week. Use `0 3,15 * * *` to run checks at 03:00 and 15:00. MQTT disconnects during HTTPS maintenance requests to release TLS memory. [Field values and examples](my-esp-libraries/ScheduleManager/README.md#configure-a-job)

## Configuration bundle

Provision a stable portal DNS name with the API prefix. The bundle stores properties, MQTT settings, the validated portal URL and its ETag in `/device/bundle.json`. A 304 response skips the flash write. The template accepts bundles up to 16 KiB. When a bundle advertises `nextPortalUrl`, the device tries it on the next sync and persists it only after a successful authenticated HTTPS fetch. OTA uses the active URL.

## OTA server upload

Set `custom_firmware_version` in the `[env]` section of `platformio.ini` before building. Use `MAJOR.MINOR.PATCH`, for example `1.4.0`, and give each new release its own version. PlatformIO embeds the value as `FW_VERSION`. The ESP compares that value with the portal version and uses the running image as the source of its installed version.

Copy `.env.example` to `.env` and set `OTA_SERVER_ADDRESS`, `OTA_DEVICE_TYPE`, `OTA_EMAIL`, and `OTA_PASSWORD`. Use a server address such as `example.com/api`, without the scheme or trailing slash. `OTA_DEVICE_TYPE` is the target Device Type ID. Exported environment variables override `.env` values. The Python uploader requires `requests`.

```sh
pio run -e esp8266-ota -t upload
pio run -e esp32-c3-ota -t upload
```

The uploader reads the release version from the compiled binary and publishes that value with the file. ESP8266 firmware is compressed with gzip. ESP32-C3 firmware remains uncompressed. Devices install the published release during OTA checks.

ESP8266 OTA uploads print the BIN/GZIP byte sizes and estimate available space from the same `Flash: used ... bytes from ... bytes` counters shown by PlatformIO. The estimate subtracts used flash from the build's firmware limit and compares the gzip size against that budget. An oversized gzip stops publication. This assumes devices run firmware of the same size and use the same layout as this build; sector alignment is not included. It is not a remote-device compatibility check. Standalone uploads without matching build metadata show `UNAVAILABLE` instead of claiming compatibility.

## Local checks

```sh
python3 -m unittest discover -s test -p 'test_*.py'
```

Host checks require Python `requests`, a C++ compiler, and installed PlatformIO dependencies. Tests simulate device network/storage operations and exercise the firmware libraries without flashing hardware.
