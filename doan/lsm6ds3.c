#include "lsm6ds3.h"

#include "sl_sleeptimer.h"
#include "spi.h"

#define LSM6DS3_REG_WHO_AM_I 0x0FU
#define LSM6DS3_REG_CTRL1_XL 0x10U
#define LSM6DS3_REG_CTRL2_G  0x11U
#define LSM6DS3_REG_CTRL3_C  0x12U
#define LSM6DS3_REG_OUT_TEMP_L 0x20U
#define LSM6DS3_WHO_AM_I     0x69U

static bool read_registers(uint8_t address, uint8_t *data, uint8_t length)
{
  uint8_t command;
  uint8_t command_rx;
  uint8_t dummy_tx[14] = { 0U };

  if ((data == 0) || (length == 0U) || (length > sizeof(dummy_tx))) {
    return false;
  }

  command = (uint8_t)(address | 0x80U);
  if (length > 1U) {
    command |= 0x40U;
  }

  spi_select(true);
  if (!spi_transfer(&command, &command_rx, 1U)
      || !spi_transfer(dummy_tx, data, length)) {
    spi_select(false);
    return false;
  }

  spi_select(false);
  return true;
}

static bool write_register(uint8_t address, uint8_t value)
{
  uint8_t tx_data[2] = { (uint8_t)(address & 0x3FU), value };
  uint8_t rx_data[2];
  bool success;

  spi_select(true);
  success = spi_transfer(tx_data, rx_data, sizeof(tx_data));
  spi_select(false);
  return success;
}

static int16_t read_int16_le(const uint8_t *data)
{
  return (int16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
}

bool lsm6ds3_init(void)
{
  uint8_t who_am_i;

  spi_init();

  if (!read_registers(LSM6DS3_REG_WHO_AM_I, &who_am_i, 1U)
      || (who_am_i != LSM6DS3_WHO_AM_I)) {
    return false;
  }

  if (!write_register(LSM6DS3_REG_CTRL3_C, 0x44U)
      || !write_register(LSM6DS3_REG_CTRL1_XL, 0x40U)
      || !write_register(LSM6DS3_REG_CTRL2_G, 0x40U)) {
    return false;
  }
  sl_sleeptimer_delay_millisecond(10U);

  return true;
}

bool lsm6ds3_read(lsm6ds3_sample_t *sample)
{
  uint8_t data[14];

  if ((sample == 0) || !read_registers(LSM6DS3_REG_OUT_TEMP_L,
                                      data,
                                      (uint8_t)sizeof(data))) {
    return false;
  }

  sample->temperature_raw = read_int16_le(&data[0]);
  sample->gyro_x = read_int16_le(&data[2]);
  sample->gyro_y = read_int16_le(&data[4]);
  sample->gyro_z = read_int16_le(&data[6]);
  sample->accel_x = read_int16_le(&data[8]);
  sample->accel_y = read_int16_le(&data[10]);
  sample->accel_z = read_int16_le(&data[12]);
  return true;
}
