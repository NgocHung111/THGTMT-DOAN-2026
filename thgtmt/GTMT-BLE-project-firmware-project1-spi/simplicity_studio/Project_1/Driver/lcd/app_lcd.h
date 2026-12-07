/*
 * app_lcd.h
 *
 *  Sensor telemetry interface for the BRD4180B memory LCD.
 */

#ifndef APP_LCD_H_
#define APP_LCD_H_

#include <stdint.h>

void memlcd_app_init(void);

void memlcd_app_update(float t1_c, float humidity, float t2_c,
                       float angle_x_deg, float angle_y_deg, uint32_t period_ms);

#endif /* APP_LCD_H_ */
