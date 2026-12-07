#include "lsm6ds3.h"
#include "sl_spidrv_instances.h"
#include "sl_sleeptimer.h"

static sl_status_t lsm6ds3_write_reg(uint8_t reg, uint8_t val)
{
  uint8_t tx[2] = { (uint8_t)(reg & 0x7FU), val };
  uint8_t rx[2] = { 0 };
  Ecode_t err = SPIDRV_MTransferB(sl_spidrv_exp_handle, tx, rx, 2);
  return (err == ECODE_EMDRV_SPIDRV_OK) ? SL_STATUS_OK : SL_STATUS_TRANSMIT;
}

static sl_status_t lsm6ds3_read_regs(uint8_t start_reg, uint8_t *buf, uint8_t len)
{
  uint8_t tx[16] = { 0 };
  uint8_t rx[16] = { 0 };
  if ((uint16_t)(len + 1U) > sizeof(tx)) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  tx[0] = (uint8_t)(start_reg | 0x80U);
  Ecode_t err = SPIDRV_MTransferB(sl_spidrv_exp_handle, tx, rx, len + 1U);
  if (err != ECODE_EMDRV_SPIDRV_OK) {
    return SL_STATUS_RECEIVE;
  }
  for (uint8_t i = 0; i < len; i++) {
    buf[i] = rx[i + 1U];
  }
  return SL_STATUS_OK;
}

sl_status_t lsm6ds3_init(void)
{
  uint8_t who_am_i = 0;
  if (lsm6ds3_read_regs(LSM6DS3_REG_WHO_AM_I, &who_am_i, 1) != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }
  if (who_am_i != LSM6DS3_WHO_AM_I_VAL) {
    return SL_STATUS_NOT_FOUND;
  }

  // Bat BDU (Block Data Update) + tu dong tang dia chi thanh ghi (IF_INC = 1)
  lsm6ds3_write_reg(LSM6DS3_REG_CTRL3_C, 0x44U);
  // Cau hinh gia toc: 104 Hz, +/- 2g (0.061 mg/LSB)
  lsm6ds3_write_reg(LSM6DS3_REG_CTRL1_XL, 0x40U);
  // Tat gyro de tiet kiem nang luong (neu chi dung accel + temp noi)
  lsm6ds3_write_reg(LSM6DS3_REG_CTRL2_G, 0x00U);

  sl_sleeptimer_delay_millisecond(20);
  return SL_STATUS_OK;
}

sl_status_t lsm6ds3_read(lsm6ds3_data_t *out)
{
  if (out == NULL) {
    return SL_STATUS_NULL_POINTER;
  }
  out->valid = false;

  uint8_t who_am_i = 0;
  if (lsm6ds3_read_regs(LSM6DS3_REG_WHO_AM_I, &who_am_i, 1) != SL_STATUS_OK
      || who_am_i != LSM6DS3_WHO_AM_I_VAL) {
    return SL_STATUS_NOT_FOUND;
  }

  uint8_t raw_temp[2] = { 0 };
  if (lsm6ds3_read_regs(LSM6DS3_REG_OUT_TEMP_L, raw_temp, 2) != SL_STATUS_OK) {
    return SL_STATUS_RECEIVE;
  }
  int16_t t_raw = (int16_t)(((uint16_t)raw_temp[1] << 8) | raw_temp[0]);
  out->temp_c = 25.0f + ((float)t_raw / 16.0f);

  uint8_t raw_xl[6] = { 0 };
  if (lsm6ds3_read_regs(LSM6DS3_REG_OUTX_L_XL, raw_xl, 6) != SL_STATUS_OK) {
    return SL_STATUS_RECEIVE;
  }
  int16_t ax = (int16_t)(((uint16_t)raw_xl[1] << 8) | raw_xl[0]);
  int16_t ay = (int16_t)(((uint16_t)raw_xl[3] << 8) | raw_xl[2]);
  int16_t az = (int16_t)(((uint16_t)raw_xl[5] << 8) | raw_xl[4]);

  out->accel_x_g = (float)ax * 0.000061f;
  out->accel_y_g = (float)ay * 0.000061f;
  out->accel_z_g = (float)az * 0.000061f;
  out->valid     = true;
  return SL_STATUS_OK;
}
