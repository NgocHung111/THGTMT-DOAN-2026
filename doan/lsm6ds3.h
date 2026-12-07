#ifndef LSM6DS3_H
#define LSM6DS3_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LSM6DS3_REG_WHO_AM_I    0x0FU
#define LSM6DS3_WHO_AM_I_VAL    0x69U
#define LSM6DS3_REG_CTRL1_XL    0x10U
#define LSM6DS3_REG_CTRL2_G     0x11U
#define LSM6DS3_REG_CTRL3_C     0x12U
#define LSM6DS3_REG_CTRL4_C     0x13U
#define LSM6DS3_REG_OUT_TEMP_L  0x20U

typedef enum {
  LSM6DS3_INIT_OK = 0,
  LSM6DS3_INIT_SPI_READ_ERROR,
  LSM6DS3_INIT_ID_MISMATCH,
  LSM6DS3_INIT_CONFIG_ERROR
} lsm6ds3_init_result_t;

typedef struct {
  int16_t temperature_raw;
  int16_t gyro_x_raw;
  int16_t gyro_y_raw;
  int16_t gyro_z_raw;
  int16_t accel_x_raw;
  int16_t accel_y_raw;
  int16_t accel_z_raw;
  float temperature_c;
  float gyro_x_dps;
  float gyro_y_dps;
  float gyro_z_dps;
  float accel_x_g;
  float accel_y_g;
  float accel_z_g;
} lsm6ds3_sample_t;

lsm6ds3_init_result_t lsm6ds3_init(uint8_t *who_am_i);
bool lsm6ds3_read(lsm6ds3_sample_t *sample);

#ifdef __cplusplus
}
#endif

#endif // LSM6DS3_H
