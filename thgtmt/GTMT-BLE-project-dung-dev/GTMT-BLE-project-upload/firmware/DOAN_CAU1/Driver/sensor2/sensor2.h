#ifndef SENSOR2_H
#define SENSOR2_H

#include "lsm6ds3_decode.h"

/* Sensor 2: IMU LSM6DS3 (SPI Mode 3 qua USART1).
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

/* Chi de test: bat = 1 thi gia lap loi giao tiep/WHO_AM_I (tra -1). */
void sensor2_test_corrupt(int enable);

#endif
