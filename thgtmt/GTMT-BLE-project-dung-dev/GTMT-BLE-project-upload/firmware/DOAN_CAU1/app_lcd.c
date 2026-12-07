#include "app_lcd.h"

#if defined(SL_CATALOG_GLIB_PRESENT) && defined(SL_CATALOG_MEMLCD_USART_PRESENT)
#include "sl_board_control.h"
#include "glib.h"
#include "dmd.h"
#include <stdio.h>

static GLIB_Context_t glib_ctx;
static bool lcd_ready = false;

void app_lcd_init(void)
{
  sl_board_enable_display();
  if (DMD_init(0) != DMD_OK) {
    return;
  }
  if (GLIB_contextInit(&glib_ctx) != GLIB_OK) {
    return;
  }
  glib_ctx.backgroundColor = White;
  glib_ctx.foregroundColor = Black;
  GLIB_setFont(&glib_ctx, (GLIB_Font_t *)&GLIB_FontNormal8x8);
  GLIB_clear(&glib_ctx);
  DMD_updateDisplay();
  lcd_ready = true;
}

void app_lcd_render(float t1, float h1, bool s1_ok,
                    float t2, float az2, bool s2_ok,
                    uint32_t period_ms, uint8_t dev_id)
{
  if (!lcd_ready) {
    return;
  }

  char line[24];
  GLIB_clear(&glib_ctx);

  snprintf(line, sizeof(line), "NODE ID: %u", dev_id);
  GLIB_drawStringOnLine(&glib_ctx, line, 0, GLIB_ALIGN_LEFT, 2, 2, true);

  if (s1_ok) {
    snprintf(line, sizeof(line), "T1:%.1fC H1:%.1f%%", (double)t1, (double)h1);
  } else {
    snprintf(line, sizeof(line), "AHT20: ERR");
  }
  GLIB_drawStringOnLine(&glib_ctx, line, 2, GLIB_ALIGN_LEFT, 2, 2, true);

  if (s2_ok) {
    snprintf(line, sizeof(line), "T2:%.1fC Az:%.2fg", (double)t2, (double)az2);
  } else {
    snprintf(line, sizeof(line), "LSM6DS3: ERR");
  }
  GLIB_drawStringOnLine(&glib_ctx, line, 4, GLIB_ALIGN_LEFT, 2, 2, true);

  snprintf(line, sizeof(line), "T_samp: %lums", (unsigned long)period_ms);
  GLIB_drawStringOnLine(&glib_ctx, line, 6, GLIB_ALIGN_LEFT, 2, 2, true);

  DMD_updateDisplay();
}
#else
void app_lcd_init(void)
{
}

void app_lcd_render(float t1, float h1, bool s1_ok,
                    float t2, float az2, bool s2_ok,
                    uint32_t period_ms, uint8_t dev_id)
{
  (void)t1;
  (void)h1;
  (void)s1_ok;
  (void)t2;
  (void)az2;
  (void)s2_ok;
  (void)period_ms;
  (void)dev_id;
}
#endif
