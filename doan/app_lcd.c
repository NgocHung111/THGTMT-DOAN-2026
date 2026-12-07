#include "app_lcd.h"

#include <stddef.h>
#include <stdio.h>

#include "spi.h"

#if defined(SL_CATALOG_GLIB_PRESENT) \
  && defined(SL_CATALOG_MEMLCD_USART_PRESENT)
#include "glib.h"
#include "dmd.h"
#include "sl_board_control.h"

static GLIB_Context_t glib_context;
static bool lcd_ready;

static void format_fixed(char *buffer,
                         size_t buffer_size,
                         int32_t value,
                         uint32_t fractional_scale)
{
  uint32_t magnitude;

  if (fractional_scale == 0U) {
    (void)snprintf(buffer, buffer_size, "--");
    return;
  }

  magnitude = (value < 0)
              ? (uint32_t)(-(int64_t)value)
              : (uint32_t)value;

  (void)snprintf(buffer,
                 buffer_size,
                 "%s%lu.%02lu",
                 (value < 0) ? "-" : "+",
                 (unsigned long)(magnitude / fractional_scale),
                 (unsigned long)(((magnitude % fractional_scale) * 100U)
                                 / fractional_scale));
}

static int32_t accel_raw_to_centi_g(int16_t raw)
{
  int32_t scaled = (int32_t)raw * 61;

  scaled += (scaled >= 0) ? 5000 : -5000;
  return scaled / 10000;
}

static int32_t gyro_raw_to_centi_dps(int16_t raw)
{
  int32_t scaled = (int32_t)raw * 7;

  scaled += (scaled >= 0) ? 4 : -4;
  return scaled / 8;
}

static bool draw_line(const char *text, uint8_t line)
{
  return GLIB_drawStringOnLine(&glib_context,
                               (char *)text,
                               line,
                               GLIB_ALIGN_LEFT,
                               0,
                               0,
                               true) == GLIB_OK;
}

bool app_lcd_init(void)
{
  sl_board_enable_display();

  if (!spi_set_clock_mode(usartClockMode0)
      || (DMD_init(0) != DMD_OK)
      || (GLIB_contextInit(&glib_context) != GLIB_OK)) {
    return false;
  }

  glib_context.backgroundColor = White;
  glib_context.foregroundColor = Black;
  GLIB_setFont(&glib_context, (GLIB_Font_t *)&GLIB_FontNormal8x8);
  if (GLIB_clear(&glib_context) != GLIB_OK
      || !spi_set_clock_mode(usartClockMode0)
      || (DMD_updateDisplay() != DMD_OK)) {
    return false;
  }

  lcd_ready = true;
  return true;
}

bool app_lcd_render(bool aht20_valid,
                    int16_t temperature_centi_c,
                    uint16_t humidity_centi_percent,
                    bool lsm6ds3_valid,
                    const lsm6ds3_sample_t *sample)
{
  char line[24];
  char value[16];
  int32_t scaled;

  if (!lcd_ready || (sample == NULL)) {
    return false;
  }

  if (GLIB_clear(&glib_context) != GLIB_OK
      || !draw_line("AHT20 / LSM6DS3", 0U)) {
    return false;
  }

  if (aht20_valid) {
    format_fixed(value, sizeof(value), temperature_centi_c, 100U);
    (void)snprintf(line, sizeof(line), "T:%sC", value);
    if (!draw_line(line, 1U)) {
      return false;
    }

    format_fixed(value, sizeof(value), humidity_centi_percent, 100U);
    (void)snprintf(line, sizeof(line), "H:%s%%", value);
    if (!draw_line(line, 2U)) {
      return false;
    }
  } else if (!draw_line("AHT20: ERROR", 1U)
             || !draw_line("H:--.--%", 2U)) {
    return false;
  }

  if (lsm6ds3_valid) {
    scaled = accel_raw_to_centi_g(sample->accel_x_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "ACC X:%sg", value);
    if (!draw_line(line, 4U)) {
      return false;
    }

    scaled = accel_raw_to_centi_g(sample->accel_y_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "ACC Y:%sg", value);
    if (!draw_line(line, 5U)) {
      return false;
    }

    scaled = accel_raw_to_centi_g(sample->accel_z_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "ACC Z:%sg", value);
    if (!draw_line(line, 6U)) {
      return false;
    }

    scaled = gyro_raw_to_centi_dps(sample->gyro_x_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "GX:%sdps", value);
    if (!draw_line(line, 8U)) {
      return false;
    }

    scaled = gyro_raw_to_centi_dps(sample->gyro_y_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "GY:%sdps", value);
    if (!draw_line(line, 9U)) {
      return false;
    }

    scaled = gyro_raw_to_centi_dps(sample->gyro_z_raw);
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "GZ:%sdps", value);
    if (!draw_line(line, 10U)) {
      return false;
    }

    scaled = 2500 + ((int32_t)sample->temperature_raw * 100) / 16;
    format_fixed(value, sizeof(value), scaled, 100U);
    (void)snprintf(line, sizeof(line), "LSM T:%sC", value);
    if (!draw_line(line, 12U)) {
      return false;
    }
  } else if (!draw_line("LSM6DS3: ERROR", 4U)) {
    return false;
  }

  if (!spi_set_clock_mode(usartClockMode0)) {
    return false;
  }

  return DMD_updateDisplay() == DMD_OK;
}

#else

bool app_lcd_init(void)
{
  return false;
}

bool app_lcd_render(bool aht20_valid,
                    int16_t temperature_centi_c,
                    uint16_t humidity_centi_percent,
                    bool lsm6ds3_valid,
                    const lsm6ds3_sample_t *sample)
{
  (void)aht20_valid;
  (void)temperature_centi_c;
  (void)humidity_centi_percent;
  (void)lsm6ds3_valid;
  (void)sample;
  return false;
}

#endif
