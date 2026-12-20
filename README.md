# Sylmazg Light — firmware v2.2.1, Android v2.2

DIY controller for two-wire, polarity-reversing 5 V LED strings, based on the ESP32-C3 Super Mini and parallel DRV8833 H-bridges. It provides a local web panel and a native Android pilot supporting both Wi-Fi and Bluetooth LE. No cloud account is required.

## Update v2.2.1 — stable hardware PWM

- Replaces the CPU-driven 250 us polarity timer with one ESP32-C3 LEDC hardware timer at 2 kHz, 10-bit resolution. Fixed, disjoint phase windows for GPIO4/GPIO5 and a two-tick guard preserve independent polarity groups without overlap. PWM keeps running during Wi-Fi/BLE processing; effect timing is still controlled by the main loop.
- The previous average brightness/power is retained to within PWM rounding and guard time (even A-only/B-only at 100% still use approximately half the period). No new electrical load assumptions. All eleven effects, NVS settings, API and GATT contract remain unchanged; Android v2.2 remains compatible.
- Close serial monitor, then `bash scripts/update-v221.sh /dev/ttyACM0`. Add `--publish` to push the firmware source update to the existing GitHub repository after flashing. No APK rebuild is required.
- Verify with USB `info` (hardware PWM frequency). Then compare steady mode and group A/B at 100%, 50%, 10% brightness. Host tests check all 10,201 combinations of PWM duties. Compilation and physical stability still require the actual board.
- If visible flicker remains, measure the 5 V supply at DRV8833 VM/GND while the lamps are lit, and verify stable voltage/current and module temperature. A multimeter may miss brief dips. Check supply wiring and power rating; do not loop through the laptop USB connector for the full load.

## Update v2.2 — Wi-Fi reliability and persistent IP suggestions

- ESP32-C3 Super Mini Wi-Fi TX power is limited to 8.5 dBm (workaround reported for certain SuperMini antenna layouts). Actual stability must be verified on the device.
- The panel and Android app show the actual current IP and the remembered/suggested address for each configured router. Addresses persist independently in NVS and the app. A suggested address may be stale until the controller connects; it is not proof of connectivity.
- Prefer DHCP reservations (static lease) in each router for the ESP32 station MAC shown by the USB `info` command. This avoids duplicate IP configurations. Different router subnets need separate IPs.
- Alternatively, after confirming an unused address outside the DHCP pool or reserved to this device, configure explicit static IPv4 via USB:
  - `ip0 192.168.1.50|192.168.1.1|255.255.255.0` — example address, gateway and mask for the first saved SSID. Substitute correct values for your own router.
  - `ip1 192.168.2.50|192.168.2.1|255.255.255.0` — example for the second network.
  - `ip0 dhcp` / `ip1 dhcp` restores DHCP for that network. All IP settings require `wifiapply` to restart.
  - `hint0 192.168.1.50` / `hint1 ...` stores a suggestion without assigning a static address or restarting. This does not reserve anything in the router. Never confuse a suggestion with an actual IP.
- Updates: close USB monitor, then `bash scripts/update-v22.sh /dev/ttyACM0`. It builds the v2.2 APK, tests the logic, compiles and flashes firmware, commits only the release files, pushes, and publishes GitHub release v2.2. On error it stops.
- Wi-Fi and BLE code, saved router credentials and chosen network mode remain unchanged by the flash, unless changed via USB.

## Update v2.1

- Standalone USB: serial output uses zero TX timeout, so USB logging does not wait for an open serial monitor.
- BLE: cached GATT values avoid the Arduino ESP32 3.3.5 NimBLE read callback bug ([issue #12198](https://github.com/espressif/arduino-esp32/issues/12198)).
- Android: automatic DNS-SD discovery of `_sylmazg._tcp.` on the same local network; manual IP and BLE remain available if multicast is blocked.
- Default local PIN after upgrading from v2: `12345678`. It is deliberately simple and **not a security boundary**. Use only on a trusted LAN; do not expose the HTTP control to the public internet. The code can be replaced via USB with `pin 87654321` (example), and viewed using `info`. The app has a Show/Hide code option.
- With the existing public project repository and installed dev tools, `bash scripts/update-v21.sh /dev/ttyACM0` builds the APK, flashes firmware, commits only the release files, pushes, and creates the v2.1 release. Close the monitor first. It will stop on any error.

## Hardware

- GPIO4 → IN1 + IN3; GPIO5 → IN2 + IN4.
- OUT1 + OUT3 → yellow wire; OUT2 + OUT4 → green wire.
- Common ground and 5 V supply. Refer to the documented wiring in `hardware/schematics/` and case in `hardware/case/`.
- Use the small antiparallel test LEDs with a 330 Ω resistor for initial tests. Do not power the full string through a laptop USB port. Full-load supply and DRV8833 thermal/current limits must be validated independently.
- Test firmware: `hardware_test/` (separate sketch).

## Install firmware (Ubuntu)

The Arduino ESP32 platform is deliberately pinned to **3.3.5**, which provides the BLE API used by this project. The scripts use an ESP32-C3 with 4 MB flash, USB CDC enabled and Huge APP (3 MB, no OTA). They do not erase NVS. A new flash replaces the old program but preserves saved Wi-Fi credentials and BLE access code.

```bash
bash scripts/setup-ubuntu.sh
sudo -u "$USER" -g dialout bash scripts/flash-firmware.sh /dev/ttyACM0
sudo -u "$USER" -g dialout bash scripts/monitor-firmware.sh /dev/ttyACM0
```

Type `info` followed by Enter. If startup messages are missing, press RESET or type `info`. The output shows IP, connected SSID, RSSI, radio status and local access code. Exit the monitor with Ctrl+C before flashing.

## Wi-Fi: two routers, automatic or manual

The ESP32-C3 supports 2.4 GHz Wi-Fi only. The phone may use 5 GHz when both bands are in the same LAN. Saved credentials from v1 are preserved. For first-time configuration or changes, enter these commands in the USB monitor, replacing the example names and passwords with your own — do not commit them to Git:

```text
wifi0 YOUR_FIRST_2G_SSID|YOUR_FIRST_PASSWORD
wifi1 YOUR_SECOND_2G_SSID|YOUR_SECOND_PASSWORD
wifiapply
```

The example credentials are placeholders, not actual credentials. After applying, the ESP restarts. Alternatively use `setup` to open an access point and enter the two networks at http://192.168.4.1/setup (AP Wi-Fi code printed via USB).

- **AUTO (N0)**: scans configured SSIDs upon startup/reconnection, tries the strongest detected RSSI first, and tries the other if necessary. If neither appears in the scan, it still attempts the saved networks, preferring the last successful one.
- **Network 1 (N1) / Network 2 (N2)**: tries the chosen router first, with fallback to the other. The selection is persisted. Press AUTO to rescan. The device does not scan or roam periodically during a healthy connection.
- After 30 seconds without connecting, tries the next router. After both fail, opens fallback AP and retries after a pause.
- On a healthy link it disables modem sleep and does not repeat connection attempts. When the connection is lost it waits briefly before reattempting; pending station attempts are explicitly disconnected before new credentials are applied.
- The panel displays actual connected SSID, IP, RSSI, current preference and disconnect count. Negative RSSI closer to zero is stronger. If two routers use separate subnets, switching may change IP and make the old URL inaccessible. Get the new IP through Bluetooth or USB. 
- Web panel: use the actual IP shown by `info`, or http://sylmazg-light.local if mDNS works.

## Bluetooth LE / radio modes

Default: combined Wi-Fi + BLE. BLE starts after the Wi-Fi link is stable for 15 seconds, or after the initial Wi-Fi connection cycle has failed. If Wi-Fi+BLE coexistence causes problems on a particular board, you can still use either transport independently:

- `bleon` — restart in combined mode.
- `bleoff` — restart in Wi-Fi-only mode.
- `bleonly` — restart with Wi-Fi off, direct BLE-only operation (no router needed).

These settings are persistent. To change from BLE-only back to combined, use the USB monitor and `bleon`. BLE is authenticated using the eight-digit local code printed by `info`; this application-code mechanism is not encrypted pairing. Use only in trusted local surroundings. The LAN HTTP interface is intended for a trusted private network and has no login; do not expose its port to the public internet.

## Android app (Ubuntu)

```bash
bash android/build-ubuntu.sh
```

Requirements: JDK 9+ (recommended JDK 17/21), Android SDK platform 34+, installed build-tools with aapt2/d8/zipalign/apksigner. The script uses Java 8 bytecode via `javac --release 8 -classpath android.jar` and signs with a local test key. The key is **not** in the project.

After successful build, install `android/SylmazgLight-v2.2.apk` on your Android phone. It has the same UI as the browser panel:
- Wi-Fi: enter IP or local hostname; tap Connect.
- Bluetooth: enter the code from USB monitor, authorize Nearby Devices access, then tap Find and connect. No router is needed in BLE-only mode. The app reads current network, IP and RSSI through BLE; when given an IP it fills the Wi-Fi address field.
- Select Auto or a specific network from either connection method. Prefer BLE when changing to a router on a different subnet. If BLE has been disabled, use `bleon` or `bleonly` over USB.

## Effects

Power and brightness/speed controls, eleven modes: steady light, slow breathing, wave, sequence, staggered fade, blink, high-contrast twinkle, combination, alternating blink, group A and group B. Twinkle has real zero-brightness intervals for each group and a whole-chain dark interval. The controller can control two polarity groups, not individual LEDs within a group. On boot power is OFF; selected effect, brightness and speed persist.

## USB commands

`P0/P1`: off/on. `M0…M10`: effect. `B5…B100`: brightness. `S1…S100`: speed. `N0/N1/N2`: network preference. `scan`: choose AUTO and reconnect. `info`: diagnostics. `setup/close`: AP. `wifi0/wifi1`, `wifiapply`: credentials. `bleon/bleoff/bleonly`: radio mode.

HTTP: GET /api/state, POST /api/set with form cmd and header X-Light-Control: 1. BLE: see UUID constants in firmware; authorize with K + access code, read state, address, router preference/active slot/RSSI and two SSID characteristics. 

## Test and publish

```bash
bash scripts/test-logic.sh
sudo apt install git gh
gh auth login --hostname github.com --web --git-protocol https
bash scripts/publish-github.sh
```

Publication creates a **public** GitHub repo under the authenticated account, after explicit confirmation. The script stages a release-file allowlist; never paste credentials into source or commit personal screenshots, key files, or logs. If a repository with that name already exists, the script refuses to alter it. No license has been assigned by default.

## Status

v1 hardware and USB flash tested on the ESP32-C3 by the project owner. v2 compiled and APK was published. v2.2 effect, network-selection and IPv4 validation logic tested as host C++ unit tests; shell scripts and web JS checked. The changed firmware and APK still require compilation and real-device validation on the owner's Ubuntu laptop. Simultaneous Wi-Fi+BLE stability remains a hardware test; the separate radio modes are included as a fallback.
