#include "spi.h"

#include "em_cmu.h"
#include "em_gpio.h"

#define SPI_USART              USART2
#define SPI_USART_INDEX        2U
#define SPI_BAUDRATE           1000000U
#define SPI_MOSI_PORT          gpioPortC
#define SPI_MOSI_PIN           0U
#define SPI_MISO_PORT          gpioPortC
#define SPI_MISO_PIN           1U
#define SPI_CLK_PORT           gpioPortC
#define SPI_CLK_PIN            2U
#define SPI_LCD_CS_PORT        gpioPortC
#define SPI_LCD_CS_PIN         3U
#define SPI_LSM6DS3_CS_PORT    gpioPortD
#define SPI_LSM6DS3_CS_PIN     2U
#define SPI_TRANSFER_TIMEOUT   1000000U

static bool spi_initialized;

static bool wait_for_tx_idle(void)
{
  uint32_t timeout = SPI_TRANSFER_TIMEOUT;

  while ((SPI_USART->STATUS & USART_STATUS_TXIDLE) == 0U) {
    if (--timeout == 0U) {
      return false;
    }
  }

  return true;
}

static void configure_routes(void)
{
  GPIO->USARTROUTE[SPI_USART_INDEX].TXROUTE =
    ((uint32_t)SPI_MOSI_PORT << _GPIO_USART_TXROUTE_PORT_SHIFT)
    | ((uint32_t)SPI_MOSI_PIN << _GPIO_USART_TXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[SPI_USART_INDEX].RXROUTE =
    ((uint32_t)SPI_MISO_PORT << _GPIO_USART_RXROUTE_PORT_SHIFT)
    | ((uint32_t)SPI_MISO_PIN << _GPIO_USART_RXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[SPI_USART_INDEX].CLKROUTE =
    ((uint32_t)SPI_CLK_PORT << _GPIO_USART_CLKROUTE_PORT_SHIFT)
    | ((uint32_t)SPI_CLK_PIN << _GPIO_USART_CLKROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[SPI_USART_INDEX].ROUTEEN =
    GPIO_USART_ROUTEEN_TXPEN
    | GPIO_USART_ROUTEEN_RXPEN
    | GPIO_USART_ROUTEEN_CLKPEN;
}

void spi_init(void)
{
  USART_InitSync_TypeDef init = USART_INITSYNC_DEFAULT;

  CMU_ClockEnable(cmuClock_GPIO, true);
  CMU_ClockEnable(cmuClock_USART2, true);

  GPIO_PinModeSet(SPI_MOSI_PORT, SPI_MOSI_PIN, gpioModePushPull, 0U);
  GPIO_PinModeSet(SPI_MISO_PORT, SPI_MISO_PIN, gpioModeInput, 0U);
  GPIO_PinModeSet(SPI_CLK_PORT, SPI_CLK_PIN, gpioModePushPull, 1U);
  GPIO_PinModeSet(SPI_LCD_CS_PORT, SPI_LCD_CS_PIN, gpioModePushPull, 0U);
  GPIO_PinModeSet(SPI_LSM6DS3_CS_PORT,
                  SPI_LSM6DS3_CS_PIN,
                  gpioModePushPull,
                  1U);

  init.enable = usartEnable;
  init.baudrate = SPI_BAUDRATE;
  init.databits = usartDatabits8;
  init.master = true;
  init.msbf = true;
  init.clockMode = usartClockMode3;
  init.autoCsEnable = false;
  USART_InitSync(SPI_USART, &init);
  configure_routes();
  SPI_USART->CMD = USART_CMD_CLEARRX;
  spi_initialized = true;
}

void spi_select(bool selected)
{
  if (selected) {
    GPIO_PinOutClear(SPI_LSM6DS3_CS_PORT, SPI_LSM6DS3_CS_PIN);
  } else {
    GPIO_PinOutSet(SPI_LSM6DS3_CS_PORT, SPI_LSM6DS3_CS_PIN);
  }
}

bool spi_transfer(const uint8_t *tx_data, uint8_t *rx_data, size_t length)
{
  size_t index;

  if ((tx_data == NULL) || (rx_data == NULL) || (length == 0U)) {
    return false;
  }

  if (!spi_initialized) {
    spi_init();
  }

  for (index = 0U; index < length; index++) {
    rx_data[index] = USART_SpiTransfer(SPI_USART, tx_data[index]);
  }

  return wait_for_tx_idle();
}

bool spi_set_clock_mode(USART_ClockMode_TypeDef mode)
{
  USART_InitSync_TypeDef init = USART_INITSYNC_DEFAULT;

  if ((mode != usartClockMode0) && (mode != usartClockMode3)) {
    return false;
  }
  if (!spi_initialized) {
    spi_init();
  }
  CMU_ClockEnable(cmuClock_USART2, true);

  if (!wait_for_tx_idle()) {
    return false;
  }
  if ((GPIO_PinInGet(SPI_LSM6DS3_CS_PORT, SPI_LSM6DS3_CS_PIN) == 0U)
      || (GPIO_PinInGet(SPI_LCD_CS_PORT, SPI_LCD_CS_PIN) != 0U)) {
    return false;
  }

  SPI_USART->CMD = USART_CMD_CLEARRX;
  init.enable = usartEnable;
  init.baudrate = SPI_BAUDRATE;
  init.databits = usartDatabits8;
  init.master = true;
  init.msbf = true;
  init.clockMode = mode;
  init.autoCsEnable = false;
  USART_InitSync(SPI_USART, &init);
  configure_routes();
  SPI_USART->CMD = USART_CMD_CLEARRX;

  return true;
}
