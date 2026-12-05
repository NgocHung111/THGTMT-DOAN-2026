#include "sensor1.h"
#include "sensor_crc.h"
#include "i2c.h"              /* W2/Driver/i2c */
#include "sl_sleeptimer.h"
#include <stdint.h>

#define AHT20_ADDR 0x38       /* 7-bit */

/* ---- Lop dan tiep voi driver I2C cua nhom ------------------------------
 * Gia dinh W2/Driver/i2c co 2 ham sau (dung theo phieu giao viec):
 *   I2C_TransferReturn_TypeDef i2c_write(uint8_t addr, uint8_t *buf, uint16_t len);
 *   I2C_TransferReturn_TypeDef i2c_read (uint8_t addr, uint8_t *buf, uint16_t len);
 * Neu chu ky that khac (vd addr 8-bit, hoac them tham so), chi sua 2 ham nay. */
static int bus_write(uint8_t *buf, uint16_t len)
{
  return (i2c_write(AHT20_ADDR, buf, len) == i2cTransferDone) ? 0 : -1;
}

static int bus_read(uint8_t *buf, uint16_t len)
{
  return (i2c_read(AHT20_ADDR, buf, len) == i2cTransferDone) ? 0 : -1;
}

static int s_corrupt = 0;
void sensor1_test_corrupt(int enable) { s_corrupt = enable; }

int sensor1_init(void)
{
  uint8_t st;

  sl_sleeptimer_delay_millisecond(40);          /* sau cap nguon */
  if (bus_read(&st, 1) != 0) {
    return -1;
  }
  if ((st & 0x08) == 0) {                       /* chua hieu chuan */
    uint8_t init_cmd[3] = { 0xBE, 0x08, 0x00 };
    if (bus_write(init_cmd, 3) != 0) {
      return -1;
    }
    sl_sleeptimer_delay_millisecond(10);
  }
  return 0;
}

int sensor1_start(void)
{
  uint8_t cmd[3] = { 0xAC, 0x33, 0x00 };
  return bus_write(cmd, 3);
}

int sensor1_read(float *t_c, float *rh)
{
  uint8_t b[7];

  if (bus_read(b, 7) != 0) {
    return -1;
  }
  if (b[0] & 0x80) {                            /* busy */
    return -3;
  }
  if (s_corrupt) {
    b[4] ^= 0x01;
  }
  if (sensor_crc8(b, 6) != b[6]) {
    return -2;
  }

  uint32_t rh_raw = ((uint32_t)b[1] << 12) | ((uint32_t)b[2] << 4) | (b[3] >> 4);
  uint32_t t_raw  = (((uint32_t)b[3] & 0x0F) << 16) | ((uint32_t)b[4] << 8) | b[5];
  if (rh) {
    *rh = rh_raw * 100.0f / 1048576.0f;
  }
  if (t_c) {
    *t_c = t_raw * 200.0f / 1048576.0f - 50.0f;
  }
  return 0;
}

int sensor1_measure_blocking(float *t_c, float *rh)
{
  int r = sensor1_start();
  if (r != 0) {
    return r;
  }
  sl_sleeptimer_delay_millisecond(80);
  return sensor1_read(t_c, rh);
}
