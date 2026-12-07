#ifndef SPI_H
#define SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "em_usart.h"

void spi_init(void);
void spi_select(bool selected);
bool spi_transfer(const uint8_t *tx_data, uint8_t *rx_data, size_t length);
bool spi_set_clock_mode(USART_ClockMode_TypeDef mode);

#endif
