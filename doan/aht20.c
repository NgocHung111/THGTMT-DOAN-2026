#include "aht20.h"

#include "em_i2c.h"
#include "sl_i2cspm_instances.h"
#include "sl_sleeptimer.h"

#define AHT20_ADDRESS          0x38U
#define AHT20_STATUS_CALIBRATED 0x08U
#define AHT20_STATUS_BUSY       0x80U
#define AHT20_RAW_MAX           1048576ULL
#define AHT20_TEMP_MIN_CENTI_C  (-4000)
#define AHT20_TEMP_MAX_CENTI_C  8500
#define AHT20_HUMIDITY_MAX_CENTI_PERCENT 10000U

static uint8_t crc8(const uint8_t *data, uint8_t length)
{
  uint8_t crc = 0xFFU;
  uint8_t index;
  uint8_t bit;

  for (index = 0U; index < length; index++) {
    crc ^= data[index];
    for (bit = 0U; bit < 8U; bit++) {
      crc = ((crc & 0x80U) != 0U)
            ? (uint8_t)((crc << 1) ^ 0x31U)
            : (uint8_t)(crc << 1);
    }
  }

  return crc;
}

static bool i2c_write(const uint8_t *data, uint16_t length)
{
  I2C_TransferSeq_TypeDef sequence = { 0 };

  sequence.addr = (uint16_t)(AHT20_ADDRESS << 1);
  sequence.flags = I2C_FLAG_WRITE;
  sequence.buf[0].data = (uint8_t *)data;
  sequence.buf[0].len = length;

  return I2CSPM_Transfer(sl_i2cspm_inst, &sequence) == i2cTransferDone;
}

static bool i2c_read(uint8_t *data, uint16_t length)
{
  I2C_TransferSeq_TypeDef sequence = { 0 };

  sequence.addr = (uint16_t)(AHT20_ADDRESS << 1);
  sequence.flags = I2C_FLAG_READ;
  sequence.buf[0].data = data;
  sequence.buf[0].len = length;

  return I2CSPM_Transfer(sl_i2cspm_inst, &sequence) == i2cTransferDone;
}

bool aht20_init(void)
{
  uint8_t status;
  const uint8_t initialize_command[] = { 0xBEU, 0x08U, 0x00U };

  sl_sleeptimer_delay_millisecond(40U);

  if (!i2c_read(&status, 1U)) {
    return false;
  }

  if ((status & AHT20_STATUS_CALIBRATED) == 0U) {
    if (!i2c_write(initialize_command,
                   (uint16_t)sizeof(initialize_command))) {
      return false;
    }

    sl_sleeptimer_delay_millisecond(10U);

    if (!i2c_read(&status, 1U)
        || (status & AHT20_STATUS_CALIBRATED) == 0U) {
      return false;
    }
  }

  return true;
}

bool aht20_start_measurement(void)
{
  const uint8_t measure_command[] = { 0xACU, 0x33U, 0x00U };

  return i2c_write(measure_command, (uint16_t)sizeof(measure_command));
}

aht20_read_result_t aht20_read_result(int16_t *temperature_centi_c,
                                      uint16_t *humidity_centi_percent)
{
  uint8_t data[7];
  uint32_t raw_humidity;
  uint32_t raw_temperature;
  int32_t temperature;
  uint16_t humidity;

  if ((temperature_centi_c == 0) || (humidity_centi_percent == 0)) {
    return AHT20_READ_ERROR;
  }

  if (!i2c_read(data, sizeof(data))) {
    return AHT20_READ_ERROR;
  }
  if ((data[0] & AHT20_STATUS_BUSY) != 0U) {
    return AHT20_READ_BUSY;
  }
  if ((data[0] & AHT20_STATUS_CALIBRATED) == 0U) {
    return AHT20_READ_ERROR;
  }
  if (crc8(data, 6U) != data[6]) {
    return AHT20_READ_CRC_ERROR;
  }

  raw_humidity = ((uint32_t)data[1] << 12)
                 | ((uint32_t)data[2] << 4)
                 | ((uint32_t)data[3] >> 4);
  raw_temperature = (((uint32_t)data[3] & 0x0FU) << 16)
                    | ((uint32_t)data[4] << 8)
                    | (uint32_t)data[5];

  humidity =
    (uint16_t)(((uint64_t)raw_humidity * 10000ULL) / AHT20_RAW_MAX);

  temperature = (int32_t)(((uint64_t)raw_temperature * 20000ULL)
                          / AHT20_RAW_MAX) - 5000;
  if ((temperature < AHT20_TEMP_MIN_CENTI_C)
      || (temperature > AHT20_TEMP_MAX_CENTI_C)
      || (humidity > AHT20_HUMIDITY_MAX_CENTI_PERCENT)) {
    return AHT20_READ_ERROR;
  }

  *temperature_centi_c = (int16_t)temperature;
  *humidity_centi_percent = humidity;

  return AHT20_READ_READY;
}
