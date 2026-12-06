#include "spi.h"

#include <limits.h>

#include "em_cmu.h"
#include "em_gpio.h"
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
