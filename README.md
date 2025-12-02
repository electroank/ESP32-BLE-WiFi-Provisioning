# Test Codes

This folder contains a collection of test and example projects for the Redapple-Shelfi repository. Each subfolder contains an Arduino (or PlatformIO) sketch and any helper code or notes required to run the test on an ESP32 board.

The primary goals for these test projects are:
- Demonstrate hardware features (display, audio, BLE, peripherals)
- Provide reproducible examples for debugging and validation
- Offer a base for more advanced integration work and feature enhancements

---

## Display Compatibility

Some of the test codes are written specifically for Waveshare displays (for example, the Waveshare 2.8B LCD). If you are using a different display or board, you may need to adjust the driver or configuration.

Example: Waveshare target
- The [waveshare_2.8B] folder contains sketches for the Waveshare ESP32 S3 2.8" LCD. For more details, see the Waveshare product wiki.

---

## ESP32 BLE WiFi Provisioning (wifi_ble2)

Project file: `wifi_ble2/wifi_ble2.ino`

A small Arduino sketch for general ESP32 boards that allows provisioning Wi‑Fi credentials over Bluetooth Low Energy (BLE). The device stores credentials on SPIFFS and attempts to connect on boot. A dedicated long-press button forces provisioning mode even when already configured.

### Features
- BLE provisioning with a single write format `SSID~~PASSWORD` (delimiter `~~`)
- BLE GATT Service + Characteristic with notifications for `OK` / `ERR` responses
- SPIFFS-based credential storage (`/w.txt` – first line SSID, second line password)
- Auto-connect to Wi-Fi on boot if credentials exist
- LED status indications and reset-to-BLE long-press button for recovery
- Simple buffer handling for partially split BLE writes and a timeout

### BLE & Device Details
- Device name: `ESP32-WiFi`
- Service UUID: `1234`
- Characteristic UUID: `5678`
- MTU: Requested 128 to reduce fragmentation
- Characteristic Properties: READ, WRITE, NOTIFY

Credential format and behavior:
- Write `SSID~~PASSWORD` as the write payload. If both are non-empty, the device replies `OK`, saves, and attempts to connect.
- If parsing fails or invalid format, the device responds with `ERR`.
- BLE writes may be split at the packet level; the sketch accumulates bytes in a buffer and waits for the `~~` delimiter. If data remains incomplete for 5 seconds, the buffer is cleared and `ERR` is sent.

### Where Credentials are Stored
- File: `/w.txt` on SPIFFS — the first line contains SSID and the second line contains the password.

### Buttons & LED
- Reset button pin: `RESET_BUTTON_PIN = 4` (configure as INPUT_PULLUP). Long-press (>= 5s) triggers provisioning mode by calling `WiFi.disconnect()` and `startBLE()`.
- Status LED pin: `STATUS_LED_PIN = 2`
	- `currentState == 0` — LED ON (solid)
	- `currentState == 1` — Fast blink (200ms) — connecting
	- `currentState == 2` — LED ON (solid) — connected
	- `currentState == 3` — Slow blink (1000ms) — BLE provisioning

### Quick Provisioning Steps (with nRF Connect)
1. Power on your ESP32 and open a serial monitor (115200 baud) to observe logs.
2. Use nRF Connect (or a BLE-capable client) to scan for `ESP32-WiFi`.
3. Connect to the device and find Service UUID `1234` and Characteristic UUID `5678`.
4. Use the write function to send credentials in a single write: `MySSID~~MyPassword`.
5. On success the board will respond `OK`, save the credentials to SPIFFS and attempt Wi-Fi connection.
6. If there is an error (format or timeout), you’ll receive `ERR`.

### Troubleshooting
- `SPIFFS fail` on boot:
	- Ensure SPIFFS is supported by the chosen ESP32 board core and your partition scheme has a SPIFFS or LittleFS partition. On boards without SPIFFS support, consider using NVS to store credentials instead.
- `BLE not visible` or not discoverable:
	- Ensure `startBLE()` was invoked (watch for `Start BLE` on the serial output).
	- Confirm the board supports BLE and the device is not blocked by other BLE code.
- `OK` but no Wi-Fi connect:
	- Check the SSID/password, router/SSID is in range, and that the Wi-Fi network is available.
	- Use serial logs to verify connection attempts and status.
- `ERR` from characteristic:
	- Ensure the write payload uses `~~` as delimiter.
	- Send the entire `SSID~~PASSWORD` in a single write if possible or ensure the delimiter is present only after assembling the full string.

### Build Notes / Dependencies
- Arduino/PlatformIO environment with ESP32 core installed.
- Libraries: `WiFi.h` (core), `SPIFFS.h`, `BLEDevice` & friends (core or library). Most are included with the official ESP32 Arduino core.

PlatformIO example `platformio.ini` snippet:
```
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
```

### Security Considerations
- This sketch is intended as a demonstration and is not secure for production use. By default:
	- BLE writes are not encrypted or authenticated.
	- Credentials are stored in plaintext in SPIFFS.

Recommendations for production:
- Add BLE pairing/bonding or a passcode/OTP for provisioning.
- Use NVS or a hardware-backed secure storage, or encrypt credentials before saving to SPIFFS.
- Implement additional checks before using stored credentials (e.g., test connectivity, mutual authentication).

### Suggested Improvements
- Use JSON or TLV formats for multi-field configuration.
- Secure the BLE channel with pairing/bonding and passphrase verification.
- Add a companion web app or mobile app example for provisioning (Web Bluetooth, Android/iOS).
- Add unit tests or mocks for the credential parser and BLE write handling.

---

## Other Test Subfolders
- `ESP32_TEST_ili9341` — Example code for the ILI9341 TFT display.
- `Test_codes/waveshare_2.8B` — Display driver + demo code for Waveshare 2.8"  (non-touch).
- `audioiot`, `dronebot_inmp`, `voice_display`, etc. — Experiment directories each contain READMEs and example sketches.

If your test uses a specific display model (e.g. Waveshare 2.8B), check individual folder READMEs for compatibility notes and setup instructions.

---

## Contributing
- Fork the repo and open a PR for suggested improvements or bug fixes.
- Follow consistent commit messages and include device/debug logs for reproducible bugs.

---

## License
This repository does not include a specific license file. For permissive use, consider applying the MIT License. If you'd like, we can add a `LICENSE` file to the root.

---

Questions, issues or requests? Open an issue or PR on the repository and include details of the board, OS, core version and serial logs when possible.
