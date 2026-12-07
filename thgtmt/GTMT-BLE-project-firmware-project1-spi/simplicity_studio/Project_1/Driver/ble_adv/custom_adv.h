#ifndef CUSTOM_ADV_H
#define CUSTOM_ADV_H

#include <stdint.h>

/* BLE legacy advertising packet (HuongDan/00_GIAO_UOC_CHUNG.md section 4):
 *   [Flags]  02 01 06
 *   [Name]   len 09 "TH-<dev_id>"
 *   [Manuf]  11 FF + 16 byte payload, little-endian:
 *            company FFFF | ver 1 | dev_id | seq u16 | t1*100 i16 | h1*100 u16 |
 *            t2*100 i16 | h2*100 u16 | txpow_1m i8 | status
 * Missing value (nan): 0x7FFF (t) / 0xFFFF (h).
 * status bit0 = sensor 1 has a value, bit1 = sensor 2 has a value.
 */

#define TH_ADV_MAX_LEN 31

typedef struct {
  uint8_t  dev_id;
  uint16_t seq;
  float    t1, h1, t2, h2;   // nan = missing
  int8_t   txcal;            // RSSI at 1 m
} th_adv_values_t;

/* Fill out[] with the whole advertising payload, return its length (<= 31). */
uint8_t th_adv_build(uint8_t out[TH_ADV_MAX_LEN], const th_adv_values_t *v);

#endif
