#include "lsm6ds3.h"

#include "em_usart.h"
#include "sl_sleeptimer.h"
#include "spi.h"

#define LSM6DS3_SPI_MAX_READ 14U
#define LSM6DS3_TEMPERATURE_OFFSET_C 25.0f
#define LSM6DS3_TEMPERATURE_LSB_PER_C 16.0f
#define LSM6DS3_ACCEL_SENSITIVITY_G_PER_LSB 0.000061f
#define LSM6DS3_GYRO_SENSITIVITY_DPS_PER_LSB 0.00875f

static bool lsm6ds3_write_reg(uint8_t reg, uint8_t value)
{
  uint8_t tx[2] = { (uint8_t)(reg & 0x7FU), value };
  uint8_t rx[2] = { 0U, 0U };

  if (!spi_set_clock_mode(usartClockMode3)) {
    return false;
  }

  spi_select(true);
  if (!spi_transfer(tx, rx, sizeof(tx))) {
    spi_select(false);
    return false;
  }
  spi_select(false);
  return true;
}

static bool lsm6ds3_read_regs(uint8_t start_reg,
                              uint8_t *buffer,
                              uint8_t length)
{
  uint8_t tx[LSM6DS3_SPI_MAX_READ + 1U];
  uint8_t rx[LSM6DS3_SPI_MAX_READ + 1U] = { 0U };
  uint8_t index;

  if ((buffer == NULL) || (length == 0U)
      || (length > LSM6DS3_SPI_MAX_READ)
      || !spi_set_clock_mode(usartClockMode3)) {
    return false;
  }

  tx[0] = (uint8_t)(start_reg | 0x80U);
  for (index = 1U; index <= length; index++) {
    tx[index] = 0xFFU;
  }

  spi_select(true);
  if (!spi_transfer(tx, rx, (size_t)length + 1U)) {
    spi_select(false);
    return false;
  }
  spi_select(false);

  for (index = 0U; index < length; index++) {
    buffer[index] = rx[index + 1U];
  }
  return true;
}

static int16_t lsm6ds3_decode_int16(const uint8_t *data)
{
  return (int16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
}

lsm6ds3_init_result_t lsm6ds3_init(uint8_t *who_am_i)
{
  uint8_t detected_id = 0U;

  if (who_am_i == NULL || !spi_set_clock_mode(usartClockMode3)) {
    return LSM6DS3_INIT_SPI_READ_ERROR;
  }
  *who_am_i = 0U;

  if (lsm6ds3_read_regs(LSM6DS3_REG_WHO_AM_I, &detected_id, 1U)
      == false) {
    return LSM6DS3_INIT_SPI_READ_ERROR;
  }
  *who_am_i = detected_id;
  if (detected_id != LSM6DS3_WHO_AM_I_VAL) {
    return LSM6DS3_INIT_ID_MISMATCH;
  }

  if (!lsm6ds3_write_reg(LSM6DS3_REG_CTRL4_C, 0x04U)
      || !lsm6ds3_write_reg(LSM6DS3_REG_CTRL3_C, 0x44U)
      || !lsm6ds3_write_reg(LSM6DS3_REG_CTRL1_XL, 0x40U)
      || !lsm6ds3_write_reg(LSM6DS3_REG_CTRL2_G, 0x40U)) {
    return LSM6DS3_INIT_CONFIG_ERROR;
  }

  sl_sleeptimer_delay_millisecond(20U);
  return LSM6DS3_INIT_OK;
}

bool lsm6ds3_read(lsm6ds3_sample_t *sample)
{
  uint8_t data[LSM6DS3_SPI_MAX_READ] = { 0U };

  if (sample == NULL) {
    return false;
  }
  *sample = (lsm6ds3_sample_t){ 0 };
  if (!lsm6ds3_read_regs(LSM6DS3_REG_OUT_TEMP_L,
                            data,
                            (uint8_t)sizeof(data))) {
    return false;
  }

  sample->temperature_raw = lsm6ds3_decode_int16(&data[0]);
  sample->gyro_x_raw = lsm6ds3_decode_int16(&data[2]);
  sample->gyro_y_raw = lsm6ds3_decode_int16(&data[4]);
  sample->gyro_z_raw = lsm6ds3_decode_int16(&data[6]);
  sample->accel_x_raw = lsm6ds3_decode_int16(&data[8]);
  sample->accel_y_raw = lsm6ds3_decode_int16(&data[10]);
  sample->accel_z_raw = lsm6ds3_decode_int16(&data[12]);

  sample->temperature_c = LSM6DS3_TEMPERATURE_OFFSET_C
                          + ((float)sample->temperature_raw
                             / LSM6DS3_TEMPERATURE_LSB_PER_C);
  sample->gyro_x_dps = (float)sample->gyro_x_raw
                       * LSM6DS3_GYRO_SENSITIVITY_DPS_PER_LSB;
  sample->gyro_y_dps = (float)sample->gyro_y_raw
                       * LSM6DS3_GYRO_SENSITIVITY_DPS_PER_LSB;
  sample->gyro_z_dps = (float)sample->gyro_z_raw
                       * LSM6DS3_GYRO_SENSITIVITY_DPS_PER_LSB;
  sample->accel_x_g = (float)sample->accel_x_raw
                      * LSM6DS3_ACCEL_SENSITIVITY_G_PER_LSB;
  sample->accel_y_g = (float)sample->accel_y_raw
                      * LSM6DS3_ACCEL_SENSITIVITY_G_PER_LSB;
  sample->accel_z_g = (float)sample->accel_z_raw
                      * LSM6DS3_ACCEL_SENSITIVITY_G_PER_LSB;

  return true;
}
