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

typedef enum {
  LSM6DS3_INIT_OK = 0,
  LSM6DS3_INIT_SPI_READ_ERROR,
  LSM6DS3_INIT_ID_MISMATCH,
  LSM6DS3_INIT_CONFIG_ERROR
} lsm6ds3_init_result_t;

lsm6ds3_init_result_t lsm6ds3_init(uint8_t *who_am_i);
bool lsm6ds3_read(lsm6ds3_sample_t *sample);

#endif
