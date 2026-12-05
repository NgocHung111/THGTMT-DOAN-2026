#ifndef AHT20_H
#define AHT20_H

#include <stdint.h>
#include <stdbool.h>
#include "sl_status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AHT20_I2C_ADDR  0x38U

typedef struct {
  float temperature_c;
  float humidity_rh;
  bool  valid;
} aht20_data_t;

sl_status_t aht20_init(void);
sl_status_t aht20_read(aht20_data_t *out);

#ifdef __cplusplus
}
#endif

#endif // AHT20_H
