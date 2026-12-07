/* LSM6DS3 qua SPI Mode 3 (USART2) - EFR32MG21 (emlib, Simplicity SDK 2025.6.3).
 *
 * Phan chia tai nguyen tranh trung voi cac Lab 1, 2, 3:
 *   - USART0: UART VCOM (PA05 TX, PA06 RX, PD04 VCOM_ENABLE) - Lab 1/2
 *   - I2C0  : AHT20     (PB00 SCL, PB01 SDA)                  - Lab 2
 *   - USART2: LSM6DS3   (PC00 MOSI, PC01 MISO, PC02 CLK, PD02 CS)
 */

#include "sensor2.h"
#include "em_cmu.h"
#include "em_gpio.h"
#include "em_usart.h"
#include "sl_sleeptimer.h"
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- CAU HINH CHAN VA NGOAI VI (sua tai day neu doi chan) -------------------- */
#define LSM6DS3_USART       USART2
#define LSM6DS3_USART_NUM   2
#define LSM6DS3_USART_CLK   cmuClock_USART2
#define LSM6DS3_SPI_BITRATE 1000000

#define LSM6DS3_MOSI_PORT   gpioPortC
#define LSM6DS3_MOSI_PIN    0
#define LSM6DS3_MISO_PORT   gpioPortC
#define LSM6DS3_MISO_PIN    1
#define LSM6DS3_CLK_PORT    gpioPortC
#define LSM6DS3_CLK_PIN     2
#define LSM6DS3_CS_PORT     gpioPortD   /* EXP11 (also LED0); EXP10/PC03 did not respond */
#define LSM6DS3_CS_PIN      2
/* ------------------------------------------------------------------------------ */

#define SPI_TIMEOUT_LOOPS   100000u

static int  s_corrupt = 0;
static bool s_sensor_ok = false;

void sensor2_test_corrupt(int enable) { s_corrupt = enable; }

static void cs_low(void)  { GPIO_PinOutClear(LSM6DS3_CS_PORT, LSM6DS3_CS_PIN); }
static void cs_high(void) { GPIO_PinOutSet(LSM6DS3_CS_PORT, LSM6DS3_CS_PIN); }

static void spi_rx_flush(void)
{
  while (LSM6DS3_USART->STATUS & USART_STATUS_RXDATAV) {
    (void)LSM6DS3_USART->RXDATA;
  }
}

static int spi_txrx(uint8_t tx, uint8_t *rx)
{
  uint32_t timeout = SPI_TIMEOUT_LOOPS;
  while (!(LSM6DS3_USART->STATUS & USART_STATUS_TXBL)) {
    if (--timeout == 0u) {
      return -1;
    }
  }
  LSM6DS3_USART->TXDATA = (uint32_t)tx;

  timeout = SPI_TIMEOUT_LOOPS;
  while (!(LSM6DS3_USART->STATUS & USART_STATUS_TXC)) {
    if (--timeout == 0u) {
      return -1;
    }
  }

  uint8_t data = (uint8_t)LSM6DS3_USART->RXDATA;
  if (rx != NULL) {
    *rx = data;
  }
  return 0;
}

static int reg_write(uint8_t reg, uint8_t val)
{
  spi_rx_flush();
  cs_low();
  int r = spi_txrx((uint8_t)(reg & 0x7Fu), NULL);
  if (r == 0) {
    r = spi_txrx(val, NULL);
  }
  cs_high();
  return r;
}

static int reg_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
  spi_rx_flush();
  cs_low();
  int r = spi_txrx((uint8_t)(reg | LSM6DS3_SPI_READ_BIT), NULL);
  for (uint16_t i = 0; i < len && r == 0; i++) {
    r = spi_txrx(0xFFu, &buf[i]);
  }
  cs_high();
  return r;
}

static void spi_hw_init(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);
  CMU_ClockEnable(LSM6DS3_USART_CLK, true);

  GPIO_PinModeSet(LSM6DS3_MOSI_PORT, LSM6DS3_MOSI_PIN, gpioModePushPull, 0);
  /* Pull-up tren MISO giup doc 0xFF on dinh khi rut day, tranh nhieu troi. */
  GPIO_PinModeSet(LSM6DS3_MISO_PORT, LSM6DS3_MISO_PIN, gpioModeInputPull, 1);
  GPIO_PinModeSet(LSM6DS3_CLK_PORT,  LSM6DS3_CLK_PIN,  gpioModePushPull, 1);
  GPIO_PinModeSet(LSM6DS3_CS_PORT,   LSM6DS3_CS_PIN,   gpioModePushPull, 1);

  USART_InitSync_TypeDef init = USART_INITSYNC_DEFAULT;
  init.enable    = usartEnable;
  init.baudrate  = LSM6DS3_SPI_BITRATE;
  init.databits  = usartDatabits8;
  init.master    = true;
  init.msbf      = true;
  init.clockMode = usartClockMode3;   /* SPI mode 3: CPOL=1, CPHA=1 */
  init.autoCsEnable = false;
  USART_InitSync(LSM6DS3_USART, &init);

  GPIO->USARTROUTE[LSM6DS3_USART_NUM].TXROUTE =
    ((uint32_t)LSM6DS3_MOSI_PORT << _GPIO_USART_TXROUTE_PORT_SHIFT)
    | ((uint32_t)LSM6DS3_MOSI_PIN << _GPIO_USART_TXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[LSM6DS3_USART_NUM].RXROUTE =
    ((uint32_t)LSM6DS3_MISO_PORT << _GPIO_USART_RXROUTE_PORT_SHIFT)
    | ((uint32_t)LSM6DS3_MISO_PIN << _GPIO_USART_RXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[LSM6DS3_USART_NUM].CLKROUTE =
    ((uint32_t)LSM6DS3_CLK_PORT << _GPIO_USART_CLKROUTE_PORT_SHIFT)
    | ((uint32_t)LSM6DS3_CLK_PIN << _GPIO_USART_CLKROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[LSM6DS3_USART_NUM].ROUTEEN =
    GPIO_USART_ROUTEEN_TXPEN | GPIO_USART_ROUTEEN_RXPEN | GPIO_USART_ROUTEEN_CLKPEN;
}

/* Diagnostic: raw WHO_AM_I byte, no check against the expected value. */
int sensor2_who_am_i_raw(uint8_t *who)
{
  spi_hw_init();
  return reg_read(LSM6DS3_REG_WHO_AM_I, who, 1);
}

/* Diagnostic: clock one byte out with CS high (sensor not selected). With a wire
 * MOSI(EXP4)->MISO(EXP6) the same byte must come back. */
int sensor2_spi_loopback(uint8_t tx, uint8_t *rx)
{
  spi_hw_init();
  spi_rx_flush();
  return spi_txrx(tx, rx);
}

/* Diagnostic without the USART: drive one SPI pin by hand and read PC01 (MISO).
 * which: 0 = MOSI PC00 (EXP4), 1 = CLK PC02 (EXP8), 2 = CS PD02 (EXP11).
 * Returns bit0 = MISO when pin=0, bit1 = MISO when pin=1. Jumper pin-EXP6 -> 0b10. */
int sensor2_gpio_loopback(int which)
{
  static const uint32_t routebit[3] = { GPIO_USART_ROUTEEN_TXPEN, GPIO_USART_ROUTEEN_CLKPEN, 0 };
  static const GPIO_Port_TypeDef port[3] = { LSM6DS3_MOSI_PORT, LSM6DS3_CLK_PORT, LSM6DS3_CS_PORT };
  static const uint8_t pin[3] = { LSM6DS3_MOSI_PIN, LSM6DS3_CLK_PIN, LSM6DS3_CS_PIN };
  spi_hw_init();
  GPIO->USARTROUTE[LSM6DS3_USART_NUM].ROUTEEN &= ~routebit[which];  // free the pin from USART2
  int res = 0;
  GPIO_PinOutClear(port[which], pin[which]);
  sl_sleeptimer_delay_millisecond(1);
  res |= (int)GPIO_PinInGet(LSM6DS3_MISO_PORT, LSM6DS3_MISO_PIN);
  GPIO_PinOutSet(port[which], pin[which]);
  sl_sleeptimer_delay_millisecond(1);
  res |= (int)GPIO_PinInGet(LSM6DS3_MISO_PORT, LSM6DS3_MISO_PIN) << 1;
  if (which == 0) {
    GPIO_PinOutClear(port[which], pin[which]);   // MOSI idles low; CLK (mode 3) and CS idle high
  }
  GPIO->USARTROUTE[LSM6DS3_USART_NUM].ROUTEEN |= routebit[which];   // give it back
  return res;
}

static int check_who_am_i(void)
{
  uint8_t who = 0;
  if (reg_read(LSM6DS3_REG_WHO_AM_I, &who, 1) != 0) {
    return -1;
  }
  if (s_corrupt) {
    who ^= 0x01u;
  }
  return lsm6ds3_who_am_i_ok(who) ? 0 : -1;
}

int sensor2_init(void)
{
  spi_hw_init();
  sl_sleeptimer_delay_millisecond(20);

  if (check_who_am_i() != 0) {
    s_sensor_ok = false;
    return -1;
  }
  /* BDU=1 (chot dong bo byte L/H), IF_INC=1 (tu tang dia chi khi doc nhieu byte). */
  if (reg_write(LSM6DS3_REG_CTRL3_C, 0x44u) != 0) {
    s_sensor_ok = false;
    return -1;
  }
  /* Bat gia toc 104 Hz, +/-2g (dong thoi bat cam bien nhiet do ben trong IC). */
  if (reg_write(LSM6DS3_REG_CTRL1_XL, 0x40u) != 0) {
    s_sensor_ok = false;
    return -1;
  }
  /* Bat con quay 104 Hz, +/-250 dps. */
  if (reg_write(LSM6DS3_REG_CTRL2_G, 0x40u) != 0) {
    s_sensor_ok = false;
    return -1;
  }
  sl_sleeptimer_delay_millisecond(20);
  s_sensor_ok = true;
  return 0;
}

int sensor2_read_imu(lsm6ds3_imu_t *imu)
{
  if (imu == NULL) {
    return -1;
  }
  spi_hw_init();
  if (check_who_am_i() != 0) {
    s_sensor_ok = false;
    return -1;
  }
  if (!s_sensor_ok && sensor2_init() != 0) {
    return -1;
  }

  uint8_t tbuf[2];
  if (reg_read(LSM6DS3_REG_OUT_TEMP_L, tbuf, 2) != 0) {
    s_sensor_ok = false;
    return -1;
  }
  uint8_t abuf[6];
  if (reg_read(LSM6DS3_REG_OUTX_L_XL, abuf, 6) != 0) {
    s_sensor_ok = false;
    return -1;
  }

  imu->temp_c = lsm6ds3_temp_c(tbuf);
  lsm6ds3_decode_accel_tilt(abuf, imu);
  return 0;
}

int sensor2_read(float *t_c, float *rh)
{
  lsm6ds3_imu_t imu;
  int r = sensor2_read_imu(&imu);
  if (r != 0) {
    return r;
  }
  if (t_c != NULL) {
    *t_c = imu.temp_c;
  }
  if (rh != NULL) {
    *rh = NAN;
  }
  return 0;
}
