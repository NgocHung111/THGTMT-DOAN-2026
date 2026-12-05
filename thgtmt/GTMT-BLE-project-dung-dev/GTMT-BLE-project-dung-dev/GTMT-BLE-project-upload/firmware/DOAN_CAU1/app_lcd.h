#ifndef APP_LCD_H
#define APP_LCD_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void app_lcd_init(void);
void app_lcd_render(float t1, float h1, bool s1_ok,
                    float t2, float az2, bool s2_ok,
                    uint32_t period_ms, uint8_t dev_id);

#ifdef __cplusplus
}
#endif

#endif // APP_LCD_H
