#ifndef FILTER_H
#define FILTER_H

#include <stdint.h>
#include "app_config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILTER_WINDOW_SIZE 5

typedef struct {
  float buf[FILTER_WINDOW_SIZE];
  uint8_t count;
  uint8_t idx;
} signal_filter_t;

void filter_reset(signal_filter_t *f);
float filter_update(signal_filter_t *f, float new_val, app_filter_mode_t mode);

#ifdef __cplusplus
}
#endif

#endif // FILTER_H
