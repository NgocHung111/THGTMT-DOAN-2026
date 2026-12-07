#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "sl_board_control.h"
#include "sl_status.h"
#include "em_assert.h"
#include "Driver/glib/glib.h"
#include "Driver/glib/dmd.h"
#include "Driver/lcd/app_lcd.h"
#include "Driver/lcd/lcd.h"

#define LCD_LINE_X     2
#define LCD_LINE_Y(n)  (2 + (n) * 17)

static GLIB_Context_t glibContext;
static bool lcd_initialized;

static void fmt_x100(char *out, size_t n, float value)
{
  if (isnan(value)) {
    snprintf(out, n, "--");
    return;
  }

  int x = (int)(value * 100.0f + (value < 0.0f ? -0.5f : 0.5f));
  int magnitude = (x < 0) ? -x : x;
  snprintf(out, n, "%s%d.%02d", (x < 0) ? "-" : "", magnitude / 100, magnitude % 100);
}

static void draw_line(const char *text, uint8_t line)
{
  EMSTATUS status = GLIB_drawString(&glibContext, text, strlen(text),
                                    LCD_LINE_X, LCD_LINE_Y(line), true);
  EFM_ASSERT(status == GLIB_OK);
}

void memlcd_app_init(void)
{
  sl_status_t status = sl_board_enable_display();
  EFM_ASSERT(status == SL_STATUS_OK);

  status = DMD_init(0);
  EFM_ASSERT(status == DMD_OK);

  EMSTATUS glib_status = GLIB_contextInit(&glibContext);
  EFM_ASSERT(glib_status == GLIB_OK);
  glibContext.backgroundColor = White;
  glibContext.foregroundColor = Black;

  glib_status = GLIB_setFont(&glibContext, (GLIB_Font_t *)&GLIB_FontNarrow6x8);
  EFM_ASSERT(glib_status == GLIB_OK);

  lcd_initialized = true;
}

void memlcd_app_update(float t1_c, float humidity, float t2_c,
                       float angle_x_deg, float angle_y_deg, uint32_t period_ms)
{
  if (!lcd_initialized) {
    return;
  }

  char t1[12], rh[12], t2[12], angle_x[12], angle_y[12];
  char line[24];

  fmt_x100(t1, sizeof t1, t1_c);
  fmt_x100(rh, sizeof rh, humidity);
  fmt_x100(t2, sizeof t2, t2_c);
  fmt_x100(angle_x, sizeof angle_x, angle_x_deg);
  fmt_x100(angle_y, sizeof angle_y, angle_y_deg);

  EMSTATUS status = GLIB_clear(&glibContext);
  EFM_ASSERT(status == GLIB_OK);

  draw_line("EFR32 TH MONITOR", 0);

  snprintf(line, sizeof line, "AHT T: %s C", t1);
  draw_line(line, 1);
  snprintf(line, sizeof line, "AHT H: %s %%", rh);
  draw_line(line, 2);
  snprintf(line, sizeof line, "LSM T: %s C", t2);
  draw_line(line, 3);
  snprintf(line, sizeof line, "X:%s Y:%s", angle_x, angle_y);
  draw_line(line, 4);
  snprintf(line, sizeof line, "PERIOD: %lu ms", (unsigned long)period_ms);
  draw_line(line, 5);

  if (isnan(t1_c) && isnan(humidity) && isnan(t2_c)) {
    draw_line("WAITING FOR DATA", 6);
  } else if (isnan(t1_c) || isnan(humidity) || isnan(t2_c)) {
    draw_line("SENSOR ERROR", 6);
  } else {
    draw_line("SENSORS: OK", 6);
  }

  status = lcd_refresh(lcd_get());
  EFM_ASSERT(status == SL_STATUS_OK);
  status = DMD_updateDisplay();
  EFM_ASSERT(status == DMD_OK);
}
