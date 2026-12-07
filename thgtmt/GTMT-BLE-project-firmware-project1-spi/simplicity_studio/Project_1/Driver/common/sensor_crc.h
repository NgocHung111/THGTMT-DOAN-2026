#ifndef SENSOR_CRC_H
#define SENSOR_CRC_H

#include <stdint.h>

/* CRC-8: poly 0x31, init 0xFF (AHT20 / SHT31). crc8({0xBE,0xEF}) == 0x92 */
uint8_t sensor_crc8(const uint8_t *d, int n);

#endif
