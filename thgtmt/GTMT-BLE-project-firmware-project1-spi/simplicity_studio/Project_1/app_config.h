#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>
#include <stdbool.h>
#include "sl_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  FILTER_NONE = 0,
  FILTER_MOVING_AVG = 1,
  FILTER_MEDIAN = 2
} app_filter_mode_t;

typedef struct {
  uint32_t sample_period_ms;   // Chu ky doc cam bien (ms), mac dinh 2000
  uint8_t  filter_mode;        // 0: None, 1: Moving Avg, 2: Median
  uint8_t  fields_mask;        // Bitmask chon truong du lieu gui/hien thi (mac dinh 0x0F)
  uint32_t adv_interval_ms;    // Chu ky quang ba BLE (ms), mac dinh 100
  uint8_t  device_id;          // Ma thiet bi (1, 2, 3...)
  int8_t   tx_power_1m;        // RSSI hieu chuan tai 1m (dBm), mac dinh -59
} app_config_t;

extern app_config_t g_app_cfg;

sl_status_t app_config_init(void);
sl_status_t app_config_save(void);
void app_config_reset_defaults(void);

#ifdef __cplusplus
}
#endif

#endif // APP_CONFIG_H
