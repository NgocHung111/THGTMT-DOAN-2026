#ifndef LSM6DS3_H
#define LSM6DS3_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  int16_t temperature_raw;
  int16_t gyro_x;
  int16_t gyro_y;
  int16_t gyro_z;
  int16_t accel_x;
  int16_t accel_y;
  int16_t accel_z;
} lsm6ds3_sample_t;

bool lsm6ds3_init(void);
bool lsm6ds3_read(lsm6ds3_sample_t *sample);

#endif
