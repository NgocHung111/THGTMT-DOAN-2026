#include "spi.h"

#include <limits.h>

#include "em_cmu.h"
#include "em_gpio.h"
#include "em_usart.h"
#include "sl_clock_manager.h"
#include "sl_spidrv_exp_config.h"
#include "sl_spidrv_instances.h"

#define SPI_CS_PORT SL_SPIDRV_EXP_CS_PORT
#define SPI_CS_PIN  SL_SPIDRV_EXP_CS_PIN

void spi_init(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);
  GPIO_PinModeSet(SPI_CS_PORT, SPI_CS_PIN, gpioModePushPull, 1U);
}

void spi_select(bool selected)
{
  if (selected) {
    GPIO_PinOutClear(SPI_CS_PORT, SPI_CS_PIN);
  } else {
    GPIO_PinOutSet(SPI_CS_PORT, SPI_CS_PIN);
  }
}

void spi_restore_sensor_bus(void)
{
  USART_InitSync_TypeDef init = USART_INITSYNC_DEFAULT;
  uint32_t usart_index = SL_SPIDRV_EXP_PERIPHERAL_NO;

  sl_clock_manager_enable_bus_clock(SL_BUS_CLOCK_GPIO);
  sl_clock_manager_enable_bus_clock(SL_BUS_CLOCK_USART2);

  init.baudrate = SL_SPIDRV_EXP_BITRATE;
  init.clockMode = usartClockMode3;
  init.msbf = true;
  init.databits = usartDatabits8;
  USART_InitSync(SL_SPIDRV_EXP_PERIPHERAL, &init);

  GPIO_PinModeSet(SL_SPIDRV_EXP_TX_PORT, SL_SPIDRV_EXP_TX_PIN,
                  gpioModePushPull, 0U);
  GPIO_PinModeSet(SL_SPIDRV_EXP_RX_PORT, SL_SPIDRV_EXP_RX_PIN,
                  gpioModeInput, 0U);
  GPIO_PinModeSet(SL_SPIDRV_EXP_CLK_PORT, SL_SPIDRV_EXP_CLK_PIN,
                  gpioModePushPull, 1U);

  GPIO->USARTROUTE[usart_index].TXROUTE =
    ((uint32_t)SL_SPIDRV_EXP_TX_PORT << _GPIO_USART_TXROUTE_PORT_SHIFT)
    | ((uint32_t)SL_SPIDRV_EXP_TX_PIN << _GPIO_USART_TXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[usart_index].RXROUTE =
    ((uint32_t)SL_SPIDRV_EXP_RX_PORT << _GPIO_USART_RXROUTE_PORT_SHIFT)
    | ((uint32_t)SL_SPIDRV_EXP_RX_PIN << _GPIO_USART_RXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[usart_index].CLKROUTE =
    ((uint32_t)SL_SPIDRV_EXP_CLK_PORT << _GPIO_USART_CLKROUTE_PORT_SHIFT)
    | ((uint32_t)SL_SPIDRV_EXP_CLK_PIN << _GPIO_USART_CLKROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[usart_index].ROUTEEN =
    GPIO_USART_ROUTEEN_TXPEN | GPIO_USART_ROUTEEN_RXPEN
    | GPIO_USART_ROUTEEN_CLKPEN;

  USART_Enable(SL_SPIDRV_EXP_PERIPHERAL, usartEnable);
}

bool spi_transfer(const uint8_t *tx_data, uint8_t *rx_data, size_t length)
{
  if ((tx_data == NULL) || (rx_data == NULL) || (length == 0U)
      || (length > (size_t)INT_MAX)) {
    return false;
  }

  return SPIDRV_MTransferB(sl_spidrv_exp_handle,
                           tx_data,
                           rx_data,
                           (int)length) == ECODE_EMDRV_SPIDRV_OK;
}
