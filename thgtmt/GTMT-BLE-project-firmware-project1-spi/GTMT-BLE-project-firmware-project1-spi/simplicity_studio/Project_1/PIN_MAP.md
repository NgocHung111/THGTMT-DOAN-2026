# Project_1 pin map (EFR32MG21, BRD4180B)

| Function | Peripheral | EFR32 pin | EXP header |
|---|---|---|---|
| LSM6DS3 MOSI / SDI | USART2 TX | PC00 | 4 |
| LSM6DS3 MISO / SDO | USART2 RX | PC01 | 6 |
| LSM6DS3 SCK / SPC | USART2 CLK | PC02 | 8 |
| LSM6DS3 CS | GPIO (manual) | PD02 | 11 (shared with LED0; EXP10/PC03 did not respond) |
| AHT20 SCL | I2C0 | PB00 | 7 (shared with BTN0) |
| AHT20 SDA | I2C0 | PB01 | 9 (shared with BTN1) |
| UART to PC TX | USART0 | PA05 | via USB VCOM |
| UART to PC RX | USART0 | PA06 | via USB VCOM |
| VCOM enable | GPIO | PD04 | - |
| Power | - | 3V3 | 20 |
| Ground | - | GND | 1 |

## Notes

- SPI: mode 3 (CPOL=1, CPHA=1), 1 MHz, MSB first. Driver: `Driver/sensor2/sensor2.c`.
- The BRD4180B memory LCD also uses USART2 TX/CLK (PC00/PC02), with PC03 as LCD CS and SPI mode 0. The LCD and LSM6DS3 share the USART but have separate CS pins; each driver restores its own mode/routes before use. Do not select both devices at once.
- The LSM6DS3 has no humidity sensor, so `h2` is always `nan`. A DHT11 driver is kept in `../sensor2_dht11_backup/`.
- I2C: AHT20 at address 0x38. Driver: `Driver/i2c/i2c.c` + `Driver/sensor1/sensor1.c`.
- UART: 115200 8N1. Driver: `Driver/uart/uart.c`.
- Power both sensors from 3.3 V only; tie all grounds together.
- EXP numbers checked against the SDK board config (brd4180b_brd4001a/brd4002a). EXP 15/16 are not connected on BRD4180B; EXP 17/19 are the kit board-ID bus, not EFR32 pins.
