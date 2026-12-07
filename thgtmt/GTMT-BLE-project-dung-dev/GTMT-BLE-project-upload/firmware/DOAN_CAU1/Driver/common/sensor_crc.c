#include "sensor_crc.h"

uint8_t sensor_crc8(const uint8_t *d, int n)
{
  uint8_t c = 0xFF;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) {
      c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
    }
  }
  return c;
}
