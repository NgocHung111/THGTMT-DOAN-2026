#ifndef APP_LCD_H
#define APP_LCD_H

#include <stdbool.h>
#include <stdint.h>

#include "lsm6ds3.h"

bool app_lcd_init(void);
bool app_lcd_render(bool aht20_valid,
                    int16_t temperature_centi_c,
                    uint16_t humidity_centi_percent,
                    bool lsm6ds3_valid,
                    const lsm6ds3_sample_t *sample);

#endif
