#include "custom_adv.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TH_ADV_COMPANY_ID 0xFFFFu
#define TH_ADV_VER        1u

static uint8_t *put16(uint8_t *p, uint16_t x)
{
  p[0] = (uint8_t)(x & 0xFFu);
  p[1] = (uint8_t)(x >> 8);
  return p + 2;
}

/* value*100 rounded; missing or out of range -> sentinel */
static uint16_t temp_x100(float v)
{
  if (isnan(v) || v < -327.0f || v > 327.0f) {
    return 0x7FFFu;
  }
  return (uint16_t)(int16_t)lroundf(v * 100.0f);
}

static uint16_t hum_x100(float v)
{
  if (isnan(v) || v < 0.0f || v > 655.0f) {
    return 0xFFFFu;
  }
  return (uint16_t)lroundf(v * 100.0f);
}

uint8_t th_adv_build(uint8_t out[TH_ADV_MAX_LEN], const th_adv_values_t *v)
{
  uint8_t *p = out;

  *p++ = 0x02; *p++ = 0x01; *p++ = 0x06;              /* flags: LE general discoverable, no BR/EDR */

  char name[8];
  int n = snprintf(name, sizeof name, "TH-%u", v->dev_id);   /* "TH-1".."TH-255" */
  *p++ = (uint8_t)(n + 1);
  *p++ = 0x09;                                        /* complete local name */
  memcpy(p, name, (size_t)n);
  p += n;

  uint16_t t1 = temp_x100(v->t1), h1 = hum_x100(v->h1);
  uint16_t t2 = temp_x100(v->t2), h2 = hum_x100(v->h2);
  uint8_t status = 0;
  if (t1 != 0x7FFFu || h1 != 0xFFFFu) {
    status |= 0x01u;
  }
  if (t2 != 0x7FFFu || h2 != 0xFFFFu) {
    status |= 0x02u;
  }

  *p++ = 0x11;                                        /* 1 type byte + 16 payload bytes */
  *p++ = 0xFF;                                        /* manufacturer specific data */
  p = put16(p, TH_ADV_COMPANY_ID);
  *p++ = TH_ADV_VER;
  *p++ = v->dev_id;
  p = put16(p, v->seq);
  p = put16(p, t1);
  p = put16(p, h1);
  p = put16(p, t2);
  p = put16(p, h2);
  *p++ = (uint8_t)v->txcal;
  *p++ = status;

  return (uint8_t)(p - out);                          /* 3 + (2+name) + 18 <= 29 */
}
