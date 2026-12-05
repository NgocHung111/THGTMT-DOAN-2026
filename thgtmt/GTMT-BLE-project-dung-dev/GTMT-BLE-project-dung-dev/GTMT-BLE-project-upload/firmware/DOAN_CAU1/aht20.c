#include "aht20.h"
#include "sl_i2cspm_instances.h"
#include "sl_sleeptimer.h"

static uint8_t aht20_crc8(const uint8_t *data, uint8_t len)
{
  uint8_t crc = 0xFFU;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; b++) {
      if (crc & 0x80U) {
        crc = (uint8_t)((crc << 1) ^ 0x31U);
      } else {
        crc <<= 1;
      }
    }
  }
  return crc;
}

static I2C_TransferReturn_TypeDef i2c_write_bytes(const uint8_t *buf, uint16_t len)
{
  I2C_TransferSeq_TypeDef seq;
  seq.addr        = (uint16_t)(AHT20_I2C_ADDR << 1);
  seq.flags       = I2C_FLAG_WRITE;
  seq.buf[0].data = (uint8_t *)buf;
  seq.buf[0].len  = len;
  seq.buf[1].data = NULL;
  seq.buf[1].len  = 0;
  return I2CSPM_Transfer(sl_i2cspm_inst, &seq);
}

static I2C_TransferReturn_TypeDef i2c_read_bytes(uint8_t *buf, uint16_t len)
{
  I2C_TransferSeq_TypeDef seq;
  seq.addr        = (uint16_t)(AHT20_I2C_ADDR << 1);
  seq.flags       = I2C_FLAG_READ;
  seq.buf[0].data = buf;
  seq.buf[0].len  = len;
  seq.buf[1].data = NULL;
  seq.buf[1].len  = 0;
  return I2CSPM_Transfer(sl_i2cspm_inst, &seq);
}

sl_status_t aht20_init(void)
{
  sl_sleeptimer_delay_millisecond(40);
  uint8_t init_cmd[3] = { 0xBEU, 0x08U, 0x00U };
  if (i2c_write_bytes(init_cmd, sizeof(init_cmd)) != i2cTransferDone) {
    return SL_STATUS_TRANSMIT;
  }
  sl_sleeptimer_delay_millisecond(15);
  return SL_STATUS_OK;
}

sl_status_t aht20_read(aht20_data_t *out)
{
  if (out == NULL) {
    return SL_STATUS_NULL_POINTER;
  }
  out->valid = false;

  uint8_t trig_cmd[3] = { 0xACU, 0x33U, 0x00U };
  if (i2c_write_bytes(trig_cmd, sizeof(trig_cmd)) != i2cTransferDone) {
    return SL_STATUS_TRANSMIT;
  }

  uint8_t rx[7] = { 0 };
  bool ready = false;
  for (uint8_t attempt = 0; attempt < 10; attempt++) {
    sl_sleeptimer_delay_millisecond(10);
    if (i2c_read_bytes(rx, sizeof(rx)) != i2cTransferDone) {
      return SL_STATUS_RECEIVE;
    }
    if ((rx[0] & 0x80U) == 0U) {
      ready = true;
      break;
    }
  }

  if (!ready) {
    return SL_STATUS_TIMEOUT;
  }

  if (aht20_crc8(rx, 6) != rx[6]) {
    return SL_STATUS_INVALID_SIGNATURE;
  }

  uint32_t raw_hum  = ((uint32_t)rx[1] << 12) | ((uint32_t)rx[2] << 4) | ((uint32_t)(rx[3] >> 4));
  uint32_t raw_temp = (((uint32_t)rx[3] & 0x0FU) << 16) | ((uint32_t)rx[4] << 8) | (uint32_t)rx[5];

  out->humidity_rh   = ((float)raw_hum / 1048576.0f) * 100.0f;
  out->temperature_c = ((float)raw_temp / 1048576.0f) * 200.0f - 50.0f;
  out->valid         = true;
  return SL_STATUS_OK;
}
