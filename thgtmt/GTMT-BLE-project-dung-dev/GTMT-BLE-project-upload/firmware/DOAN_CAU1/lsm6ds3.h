#ifndef LSM6DS3_H
#define LSM6DS3_H

#include <stdint.h>
#include <stdbool.h>
#include "sl_status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LSM6DS3_REG_WHO_AM_I   0x0FU
#define LSM6DS3_WHO_AM_I_VAL   0x69U
#define LSM6DS3_REG_CTRL1_XL   0x10U
#define LSM6DS3_REG_CTRL2_G    0x11U
#define LSM6DS3_REG_CTRL3_C    0x12U
#define LSM6DS3_REG_OUT_TEMP_L 0x20U
#define LSM6DS3_REG_OUTX_L_XL  0x28U

typedef struct {
  float accel_x_g;
  float accel_y_g;
  float accel_z_g;
  float temp_c;
  bool  valid;
} lsm6ds3_data_t;

sl_status_t lsm6ds3_init(void);
sl_status_t lsm6ds3_read(lsm6ds3_data_t *out);

#ifdef __cplusplus
}
#endif

#endif // LSM6DS3_H
