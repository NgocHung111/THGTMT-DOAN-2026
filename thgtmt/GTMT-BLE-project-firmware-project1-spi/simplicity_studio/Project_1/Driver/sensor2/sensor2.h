#ifndef SENSOR2_H
#define SENSOR2_H

#include "lsm6ds3_decode.h"

/* Sensor 2: IMU LSM6DS3 (SPI Mode 3 qua USART2).
 *
 * Ma tra ve:
 *    0  OK
 *   -1  loi bus SPI / sai WHO_AM_I (!= 0x69) / rut day / timeout
 *
 * Luu y: LSM6DS3 khong co do am, nen sensor2_read() gan *rh = NAN.
 * Dung them sensor2_read_imu() de lay gia toc (g) va goc nghieng (do).
 */

int sensor2_init(void);
int sensor2_read(float *t_c, float *rh);
int sensor2_read_imu(lsm6ds3_imu_t *imu);

/* Diagnostic: read WHO_AM_I (0x0F) raw. Returns 0 if the SPI transfer ran. */
int sensor2_who_am_i_raw(uint8_t *who);

/* Diagnostic: send one byte with CS high, return what MISO read back. */
int sensor2_spi_loopback(uint8_t tx, uint8_t *rx);

/* Diagnostic: drive one SPI pin by GPIO (0 MOSI/EXP4, 1 CLK/EXP8, 2 CS/EXP11), read MISO.
 * bit0 = MISO when pin=0, bit1 = MISO when pin=1. */
int sensor2_gpio_loopback(int which);

/* Chi de test: bat = 1 thi gia lap loi giao tiep/WHO_AM_I (tra -1). */
void sensor2_test_corrupt(int enable);

#endif
