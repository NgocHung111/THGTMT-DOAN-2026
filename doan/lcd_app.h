#ifndef LCD_APP_H
#define LCD_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  bool aht20_valid;
  int16_t temperature_centi_c;
  uint16_t humidity_centi_percent;
  bool lsm6ds3_valid;
  int16_t lsm6ds3_temperature_centi_c;
  uint32_t sample_period_ms;
  uint8_t filter_mode;
  bool uart_ok;
  bool ble_active;
} lcd_app_data_t;

bool lcd_app_init(void);
bool lcd_app_update(const lcd_app_data_t *data);

#endif
