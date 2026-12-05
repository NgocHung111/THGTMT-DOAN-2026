#ifndef AHT20_H
#define AHT20_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  AHT20_READ_CRC_ERROR = -2,
  AHT20_READ_ERROR = -1,
  AHT20_READ_BUSY = 0,
  AHT20_READ_READY = 1
} aht20_read_result_t;

bool aht20_init(void);
bool aht20_start_measurement(void);
aht20_read_result_t aht20_read_result(int16_t *temperature_centi_c,
                                      uint16_t *humidity_centi_percent);

#endif
