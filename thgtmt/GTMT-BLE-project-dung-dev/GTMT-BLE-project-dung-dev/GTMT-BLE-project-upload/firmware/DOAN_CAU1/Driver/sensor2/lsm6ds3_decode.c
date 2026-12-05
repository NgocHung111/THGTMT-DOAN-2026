#include "lsm6ds3_decode.h"
#include <math.h>
#include <stddef.h>

int16_t lsm6ds3_le_s16(const uint8_t b[2])
{
  return (int16_t)(((uint16_t)b[1] << 8) | b[0]);
}

float lsm6ds3_temp_c(const uint8_t buf[2])
{
  return 25.0f + (float)lsm6ds3_le_s16(buf) / LSM6DS3_TEMP_SENS;
}

void lsm6ds3_decode_accel_tilt(const uint8_t buf[6], lsm6ds3_imu_t *out)
{
  if (out == NULL) {
    return;
  }

  const float rad_to_deg = 57.2957795f;
  float ax = (float)lsm6ds3_le_s16(&buf[0]) * LSM6DS3_ACCEL_G_PER_LSB;
  float ay = (float)lsm6ds3_le_s16(&buf[2]) * LSM6DS3_ACCEL_G_PER_LSB;
  float az = (float)lsm6ds3_le_s16(&buf[4]) * LSM6DS3_ACCEL_G_PER_LSB;

  out->ax_g = ax;
  out->ay_g = ay;
  out->az_g = az;
  out->angle_x_deg = atan2f(ay, sqrtf(ax * ax + az * az)) * rad_to_deg;
  out->angle_y_deg = atan2f(-ax, sqrtf(ay * ay + az * az)) * rad_to_deg;
}

int lsm6ds3_who_am_i_ok(uint8_t val)
{
  return val == LSM6DS3_WHO_AM_I_VAL;
}
