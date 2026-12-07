#ifndef SENSOR_CRC_H
#define SENSOR_CRC_H

#include <stdint.h>

/* CRC-8, da thuc 0x31, init 0xFF (dung cho AHT20 va SHT31).
 * Tu kiem: sensor_crc8({0xBE,0xEF}, 2) == 0x92 (datasheet SHT31). */
uint8_t sensor_crc8(const uint8_t *d, int n);

#endif
