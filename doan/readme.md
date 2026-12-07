# EFR32MG21 AHT20 + LSM6DS3 Sensor Monitor

This project is based on the Silicon Labs Bluetooth SoC-Empty template. It
reads AHT20 temperature/humidity over I2C and all LSM6DS3 temperature,
accelerometer, and gyroscope axes over SPI. It displays the measurements on
the SHARP Memory LCD, sends checksummed measurement/configuration frames over
VCOM, and advertises as `TH-1`.

> Note: this example expects a specific Gecko Bootloader to be present on your device. For details see the Troubleshooting section.

## Getting Started

### Sensor Wiring

Use 3.3 V and a common ground. The project configures AHT20 I2C on PB01 (SDA)
and PB00 (SCL), at 100 kHz. The AHT20 uses 7-bit address `0x38`.

USART2 is shared by the LSM6DS3 and the SHARP Memory LCD. PC00 is MOSI/TX,
PC01 is MISO/RX for the sensor only, PC02 is SCLK, PC03 is the LCD active-high
SCS, and PD02 is the sensor active-low CS. The firmware switches USART2
between SPI Mode 3 for the LSM6DS3 and Mode 0 for the LCD using synchronous
polling transfers at 1 MHz; chip selects are GPIO-controlled. PA00 supplies LCD
EXTCOMIN and PD04 enables the display. GPIO control for the board VCOM enable
is disabled; USART0 remains configured on PA05/PA06. Since the board circuitry
may share the VCOM enable net with PD04, verify VCOM logging on the BRD4001A
after flashing. The AHT20 wiring remains PB01 SDA and PB00 SCL. Both sensors
use 3.3 V and share ground. The AHT20 CRC-8 is checked on every completed
sample.

The project manifest currently targets Simplicity SDK 2024.6.2. Open the
project's `.slcp` file in Simplicity Studio and regenerate the project after
changing project components or source files.

To learn the Bluetooth technology basics, see [UG103.14: Bluetooth LE Fundamentals](https://www.silabs.com/documents/public/user-guides/ug103-14-fundamentals-ble.pdf).

To get started with Silicon Labs Bluetooth and Simplicity Studio, see [QSG169: Bluetooth SDK v3.x Quick Start Guide](https://www.silabs.com/documents/public/quick-start-guides/qsg169-bluetooth-sdk-v3x-quick-start-guide.pdf).

The term SoC stands for "System on Chip", meaning that this is a standalone application that runs on the EFR32/BGM and does not require any external MCU or other active components to operate.

As the name implies, the example is an (almost) empty template that has only the bare minimum to make a working Bluetooth application. This skeleton can be extended with the application logic.

The development of a Bluetooth applications consist of three main steps:

* Designing the GATT database
* Responding to the events raised by the Bluetooth stack
* Implementing additional application logic

These steps are covered in the following sections. To learn more about programming an SoC application, see [UG434: Silicon Labs Bluetooth ® C Application Developer's Guide for SDK v3.x](https://www.silabs.com/documents/public/user-guides/ug434-bluetooth-c-soc-dev-guide-sdk-v3x.pdf).

## Designing the GATT Database

The SOC-empty example implements a basic GATT database. GATT definitions (services/characteristics) can be extended using the GATT Configurator, which can be found under Advanced Configurators in the Software Components tab of the Project Configurator. To open the Project Configurator, open the .slcp file of the project.

![Opening GATT Configurator](image/readme_img1.png)

To learn how to use the GATT Configurator, see [UG438: GATT Configurator User’s Guide for Bluetooth SDK v3.x](https://www.silabs.com/documents/public/user-guides/ug438-gatt-configurator-users-guide-sdk-v3x.pdf).

## Responding to Bluetooth Events

A Bluetooth application is event driven. The Bluetooth stack generates events e.g., when a remote device connects or disconnects or when it writes a characteristic in the local GATT database. The application has to handle these events in the `sl_bt_on_event()` function. The prototype of this function is implemented in *app.c*. To handle more events, the switch-case statement of this function is to be extended. For the list of Bluetooth events, see the online [Bluetooth API Reference](https://docs.silabs.com/bluetooth/latest/).

## Implementing Application Logic

Additional application logic has to be implemented in the `app_init()` and `app_process_action()` functions. Find the definitions of these functions in *app.c*. The `app_init()` function is called once when the device is booted, and `app_process_action()` is called repeatedly in a while(1) loop. For example, you can poll peripherals in this function. To save energy and to have this function called at specific intervals only, for example once every second, use the services of the [Sleeptimer](https://docs.silabs.com/gecko-platform/latest/service/api/group-sleeptimer). If you need a more sophisticated application, consider using RTOS (see [AN1260: Integrating v3.x Silicon Labs Bluetooth Applications with Real-Time Operating Systems](https://www.silabs.com/documents/public/application-notes/an1260-integrating-v3x-bluetooth-applications-with-rtos.pdf)).

## Sensor Beacon Features

* Samples the AHT20 at a configurable default period of 1000 ms, and the
  LSM6DS3 and display at 250 ms intervals.
* Displays AHT20 temperature/humidity and all three LSM6DS3 accelerometer and
  gyroscope axes, plus LSM6DS3 temperature, on the 128x128 Memory LCD.
* Supports `none`, 3-sample moving-average, and 3-sample median filtering.
* Sends `$DATA,dev,seq,t1,h1,t2,nan,period_ms` frames over VCOM and preserves
  the existing BLE advertising payload. Frames use `$BODY*CS\n`, where `CS`
  is the two-digit XOR of the body bytes. `nan` marks missing sensor data;
  LSM6DS3 humidity is not measured.
* Accepts `$GET` and `$SET,PERIOD,value`, `$SET,FILTER,value`, and
  `$SET,ADVINT,value`; valid settings receive ACK plus CFG replies. Period is
  1000–3600000 ms, filter is 0–2, and BLE advertising interval is
  20–10000 ms.
* Advertises a version-1 14-byte manufacturer payload compatible with the
  companion Flutter decoder, including AHT20 and LSM6DS3 temperature and
  validity markers.
* Reports detected sensor initialization failures over the framed VCOM
  stream and uses invalid-value markers instead of fabricated measurements.

## Testing the Sensor Beacon

To test the sensor beacon:

1. Regenerate, build, and flash the project to the board.
2. Make sure a bootloader is installed. See the Troubleshooting section.
3. Use a BLE scanner and find the device advertising as `TH-1`.
4. Decode the manufacturer data using version 1: device ID, sequence, AHT20
   temperature/humidity, LSM6DS3 temperature, invalid LSM6DS3 humidity, TXCAL,
   and status.
5. Open VCOM at 115200 baud, 8-N-1, no flow control. Use a serial terminal that
   can send the checksummed commands above; do not use a plain text console
   while the framed protocol is active.

## Troubleshooting

### Bootloader Issues

Note that Example Projects do not include a bootloader. However, Bluetooth-based Example Projects expect a bootloader to be present on the device in order to support device firmware upgrade (DFU). To get your application to work, you should either 
- flash the proper bootloader or
- remove the DFU functionality from the project.

**If you do not wish to add a bootloader**, then remove the DFU functionality by uninstalling the *Bootloader Application Interface* software component -- and all of its dependants. This will automatically put your application code to the start address of the flash, which means that a bootloader is no longer needed, but also that you will not be able to upgrade your firmware.

**If you want to add a bootloader**, then either 
- Create a bootloader project, build it and flash it to your device. Note that different projects expect different bootloaders:
  - for NCP and RCP projects create a *BGAPI UART DFU* type bootloader
  - for SoC projects on Series 2 devices create a *Bluetooth Apploader OTA DFU* type bootloader

- or run a precompiled Demo on your device from the Launcher view before flashing your application. Precompiled demos flash both bootloader and application images to the device. Flashing your own application image after the demo will overwrite the demo application but leave the bootloader in place. 
  - For NCP and RCP projects, flash the *Bluetooth - NCP* demo.
  - For SoC projects, flash the *Bluetooth - SoC Thermometer* demo.

**Important Notes:** 
- when you flash your application image to the device, use the *.hex* or *.s37* output file. Flashing *.bin* files may overwrite (erase) the bootloader.

- On Series 2 devices SoC example projects require a *Bluetooth Apploader OTA DFU* type bootloader by default. This bootloader needs a lot of flash space and does not fit into the regular bootloader area, hence the application start address must be shifted. This shift is automatically done by the *Apploader Support for Applications* software component, which is installed by default. If you want to use any other bootloader type, you should remove this software component in order to shift the application start address back to the end of the regular bootloader area. Note, that in this case you cannot do OTA DFU with Apploader, but you can still implement application-level OTA DFU by installing the *Application OTA DFU* software component instead of *In-place OTA DFU*.

For more information on bootloaders, see [UG103.6: Bootloader Fundamentals](https://www.silabs.com/documents/public/user-guides/ug103-06-fundamentals-bootloading.pdf) and [UG489: Silicon Labs Gecko Bootloader User's Guide for GSDK 4.0 and Higher](https://cn.silabs.com/documents/public/user-guides/ug489-gecko-bootloader-user-guide-gsdk-4.pdf).


### Programming the Radio Board

Before programming the radio board mounted on the mainboard, make sure the power supply switch is in the AEM position (right side) as shown below.

![Radio board power supply switch](image/readme_img0.png)


## Resources

[Bluetooth Documentation](https://docs.silabs.com/bluetooth/latest/)

[UG103.14: Bluetooth LE Fundamentals](https://www.silabs.com/documents/public/user-guides/ug103-14-fundamentals-ble.pdf)

[QSG169: Bluetooth SDK v3.x Quick Start Guide](https://www.silabs.com/documents/public/quick-start-guides/qsg169-bluetooth-sdk-v3x-quick-start-guide.pdf)

[UG434: Silicon Labs Bluetooth ® C Application Developer's Guide for SDK v3.x](https://www.silabs.com/documents/public/user-guides/ug434-bluetooth-c-soc-dev-guide-sdk-v3x.pdf)

[Bluetooth Training](https://www.silabs.com/support/training/bluetooth)

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).