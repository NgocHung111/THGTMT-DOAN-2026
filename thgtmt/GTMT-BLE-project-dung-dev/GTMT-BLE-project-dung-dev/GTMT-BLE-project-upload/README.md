# GTMT BLE project handoff

This bundle contains the Flutter phone app and the EFR32MG21/BRD4180B
Simplicity Studio project with the AHT20 and LSM6DS3 drivers.

## Contents

- `th_app/`: Flutter Android app source, tests, and Android permissions.
- `firmware/DOAN_CAU1/`: Simplicity Studio project, sensor drivers, generated
  project configuration, and pin-tool configuration.

Generated build outputs, Android/Flutter caches, the local Android SDK path,
and the Silicon Labs SDK itself are not included. Install the required SDKs
locally instead.

## Board wiring

Use 3.3 V and connect the grounds together.

| Sensor | Sensor signal | BRD4180B / EFR32 pin |
|---|---|---|
| AHT20 | SCL | PB00 |
| AHT20 | SDA | PB01 |
| LSM6DS3 | MOSI / SDI | PC00 |
| LSM6DS3 | MISO / SDO | PC01 |
| LSM6DS3 | SCK / SPC | PC02 |
| LSM6DS3 | CS | PC03 |
| Both | VCC | 3V3 |
| Both | GND | GND |

The LSM6DS3 driver uses USART2 in SPI mode 3. VCOM hardware flow control is
disabled so it does not claim the sensor pins.

## Build and run the firmware

1. Install Simplicity Studio 5 and Simplicity SDK Suite `2024.6.2`.
2. Import/open `firmware/DOAN_CAU1/DOAN_CAU1.slcp`, select the BRD4180B
   target, and allow Studio to generate the project files.
3. Build and flash the project.
4. Open the J-Link CDC UART port at `115200, 8N1`. The sensor test prints
   readings approximately every 500 ms; the AHT20 conversion wait remains
   100 ms.

## Build and run the phone app

From `th_app/`, run:

```shell
flutter pub get
flutter test
flutter run
```

Use a real Android phone for BLE scanning, with Bluetooth and the requested
Bluetooth/location permissions enabled. To make a release APK, run
`flutter build apk --release`; the output is under
`build/app/outputs/flutter-apk/app-release.apk`.

## BLE integration note

The Flutter app scans for manufacturer data using company ID `0xFFFF` and the
14-byte payload defined in `th_app/lib/beacon.dart`. The included firmware
`app.c` is currently the UART sensor-reading test. It does not yet publish
that payload over BLE, so the phone app will not show these sensor readings
until the firmware advertisement is integrated with the app's expected
format.
