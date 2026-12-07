#ifndef LSM6DS3_DECODE_H
#define LSM6DS3_DECODE_H

#include <stdint.h>

/* Cac thanh ghi LSM6DS3 (SPI Mode 3: bit 7 = 1 la doc, bit 7 = 0 la ghi). */
#define LSM6DS3_REG_WHO_AM_I    0x0Fu
#define LSM6DS3_REG_CTRL1_XL    0x10u
#define LSM6DS3_REG_CTRL2_G     0x11u
#define LSM6DS3_REG_CTRL3_C     0x12u
#define LSM6DS3_REG_STATUS_REG  0x1Eu
#define LSM6DS3_REG_OUT_TEMP_L  0x20u
#define LSM6DS3_REG_OUTX_L_XL   0x28u

#define LSM6DS3_WHO_AM_I_VAL    0x69u   /* LSM6DS3 (neu dung LSM6DS3TR-C la 0x6A) */
#define LSM6DS3_SPI_READ_BIT    0x80u

/* Do nhay nhiet do theo 4_aeHD_driver.md: 16 LSB/C, offset 25 C.
 * (Neu dung LSM6DS3TR-C hay rev khac, kiem datasheet: co ban dung 256 LSB/C.) */
#define LSM6DS3_TEMP_SENS       16.0f
#define LSM6DS3_ACCEL_G_PER_LSB 0.000061f /* FS_XL = +/-2g: 0.061 mg/LSB */

typedef struct {
  float temp_c;
  float ax_g;
  float ay_g;
  float az_g;
  float angle_x_deg;
  float angle_y_deg;
} lsm6ds3_imu_t;

int16_t lsm6ds3_le_s16(const uint8_t b[2]);
float   lsm6ds3_temp_c(const uint8_t buf[2]);
void    lsm6ds3_decode_accel_tilt(const uint8_t buf[6], lsm6ds3_imu_t *out);
int     lsm6ds3_who_am_i_ok(uint8_t val);

#endif
