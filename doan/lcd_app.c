#include "lcd_app.h"

#include <stdio.h>

#include "dmd.h"
#include "glib.h"
#include "sl_board_control.h"
#include "sl_memlcd.h"
#include "spi.h"

static GLIB_Context_t glib_context;
static bool lcd_initialized;

static bool draw_line(const char *text, uint8_t line)
{
  return GLIB_drawStringOnLine(&glib_context,
                               text,
                               line,
                               GLIB_ALIGN_LEFT,
                               1,
                               0,
                               true) == GLIB_OK;
}

static void format_temperature(char *buffer,
                               size_t buffer_size,
                               bool valid,
                               int16_t value)
{
  int32_t magnitude;

  if (!valid) {
    (void)snprintf(buffer, buffer_size, "--");
    return;
  }

  magnitude = (value < 0) ? -(int32_t)value : (int32_t)value;
  (void)snprintf(buffer,
                 buffer_size,
                 "%s%ld.%02ld",
                 (value < 0) ? "-" : "",
                 (long)(magnitude / 100),
                 (long)(magnitude % 100));
}

static void format_humidity(char *buffer,
                            size_t buffer_size,
                            bool valid,
                            uint16_t value)
{
  if (!valid) {
    (void)snprintf(buffer, buffer_size, "--");
    return;
  }

  (void)snprintf(buffer,
                 buffer_size,
                 "%u.%02u",
                 (unsigned int)(value / 100U),
                 (unsigned int)(value % 100U));
}

bool lcd_app_init(void)
{
  bool result = false;

  if (sl_board_enable_display() != SL_STATUS_OK) {
    return false;
  }

  if (DMD_init(0) != DMD_OK) {
    spi_restore_sensor_bus();
    return false;
  }

  if (GLIB_contextInit(&glib_context) != GLIB_OK) {
    spi_restore_sensor_bus();
    return false;
  }

  glib_context.backgroundColor = White;
  glib_context.foregroundColor = Black;
  if (GLIB_setFont(&glib_context,
                   (GLIB_Font_t *)&GLIB_FontNarrow6x8) != GLIB_OK) {
    spi_restore_sensor_bus();
    return false;
  }

  lcd_initialized = true;
  result = true;
  spi_restore_sensor_bus();
  return result;
}

bool lcd_app_update(const lcd_app_data_t *data)
{
  char temperature[12];
  char humidity[12];
  char lsm_temperature[12];
  char line[32];
  const sl_memlcd_t *display;
  bool result = true;
  EMSTATUS display_status;

  if (!lcd_initialized || (data == NULL)) {
    return false;
  }

  display = sl_memlcd_get();
  if ((display == NULL) || (sl_memlcd_refresh(display) != SL_STATUS_OK)) {
    spi_restore_sensor_bus();
    return false;
  }

  format_temperature(temperature,
                     sizeof(temperature),
                     data->aht20_valid,
                     data->temperature_centi_c);
  format_humidity(humidity,
                  sizeof(humidity),
                  data->aht20_valid,
                  data->humidity_centi_percent);
  format_temperature(lsm_temperature,
                     sizeof(lsm_temperature),
                     data->lsm6ds3_valid,
                     data->lsm6ds3_temperature_centi_c);

  result = (GLIB_clear(&glib_context) == GLIB_OK);
  result = draw_line("TH-1 SENSOR MONITOR", 0U) && result;

  (void)snprintf(line, sizeof(line), "AHT T: %s C", temperature);
  result = draw_line(line, 1U) && result;
  (void)snprintf(line, sizeof(line), "AHT RH: %s %%", humidity);
  result = draw_line(line, 2U) && result;
  (void)snprintf(line, sizeof(line), "LSM T: %s C", lsm_temperature);
  result = draw_line(line, 3U) && result;
  (void)snprintf(line,
                 sizeof(line),
                 "Period: %lu ms",
                 (unsigned long)data->sample_period_ms);
  result = draw_line(line, 4U) && result;

  if (data->filter_mode == 1U) {
    result = draw_line("Filter: average", 5U) && result;
  } else if (data->filter_mode == 2U) {
    result = draw_line("Filter: median", 5U) && result;
  } else {
    result = draw_line("Filter: none", 5U) && result;
  }

  result = draw_line(data->uart_ok ? "UART:OK" : "UART:ERR", 6U) && result;
  result = draw_line(data->ble_active ? "BLE:ON" : "BLE:OFF", 7U) && result;

  display_status = DMD_updateDisplay();
  spi_restore_sensor_bus();
  return result && (display_status == DMD_OK);
}
