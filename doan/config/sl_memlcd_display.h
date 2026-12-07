#ifndef DOAN_SL_MEMLCD_DISPLAY_OVERRIDE_H
#define DOAN_SL_MEMLCD_DISPLAY_OVERRIDE_H

// Keep the SDK display settings while limiting the shared SPI bus to 1 MHz.
#include_next "sl_memlcd_display.h"

#undef SL_MEMLCD_SCLK_FREQ
#define SL_MEMLCD_SCLK_FREQ 1000000

#endif
