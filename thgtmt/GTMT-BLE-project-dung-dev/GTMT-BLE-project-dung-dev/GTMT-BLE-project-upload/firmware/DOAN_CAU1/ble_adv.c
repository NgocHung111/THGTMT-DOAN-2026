#include "ble_adv.h"
#include "app_config.h"
#include "sl_bt_api.h"
#include <stdio.h>
#include <string.h>

static uint8_t adv_set_handle = 0xFFU;
static bool adv_started = false;

void ble_adv_init(void)
{
  if (adv_set_handle == 0xFFU) {
    sl_bt_advertiser_create_set(&adv_set_handle);
  }
  ble_adv_restart_with_interval(g_app_cfg.adv_interval_ms);
}

void ble_adv_restart_with_interval(uint32_t interval_ms)
{
  if (adv_set_handle == 0xFFU) {
    return;
  }
  if (adv_started) {
    sl_bt_advertiser_stop(adv_set_handle);
    adv_started = false;
  }

  // Don vi cua BLE advertising interval la 0.625 ms
  uint32_t ticks = (interval_ms * 1000U) / 625U;
  if (ticks < 32U) {
    ticks = 32U; // Toi thieu 20 ms
  }
  sl_bt_advertiser_set_timing(adv_set_handle, ticks, ticks, 0, 0);
  ble_adv_update(0, 0.0f, 0.0f, 0.0f, 0.0f, 0x00U);
  sl_bt_legacy_advertiser_start(adv_set_handle, sl_bt_legacy_advertiser_non_connectable);
  adv_started = true;
}

void ble_adv_update(uint32_t seq, float t1, float h1, float t2, float az2, uint8_t status_mask)
{
  if (adv_set_handle == 0xFFU) {
    return;
  }

  // Xay dung goi tin legacy advertising toi da 31 byte:
  // [Flags: 3B] + [Complete Local Name "TH-n": 6B] + [Manufacturer Specific Data: 18B] = 27B
  uint8_t adv_buf[31];
  uint8_t idx = 0;

  // 1. Flags
  adv_buf[idx++] = 0x02U;
  adv_buf[idx++] = 0x01U;
  adv_buf[idx++] = 0x06U;

  // 2. Complete Local Name: "TH-1" (4 ky tu)
  char name_str[8];
  snprintf(name_str, sizeof(name_str), "TH-%u", (unsigned)(g_app_cfg.device_id % 10U));
  uint8_t name_len = (uint8_t)strlen(name_str);
  adv_buf[idx++] = (uint8_t)(name_len + 1U);
  adv_buf[idx++] = 0x09U;
  memcpy(&adv_buf[idx], name_str, name_len);
  idx = (uint8_t)(idx + name_len);

  // 3. Manufacturer Specific Data (Type 0xFF)
  int16_t t1_x100  = (int16_t)(t1 * 100.0f);
  uint16_t h1_x100 = (uint16_t)(h1 * 100.0f);
  int16_t t2_x100  = (int16_t)(t2 * 100.0f);
  int16_t az_x100  = (int16_t)(az2 * 100.0f);

  adv_buf[idx++] = 17U;   // Length (1 type + 16 payload)
  adv_buf[idx++] = 0xFFU; // Manufacturer Specific Data
  adv_buf[idx++] = 0xFFU; // Company ID LSB (0xFFFF test)
  adv_buf[idx++] = 0xFFU; // Company ID MSB
  adv_buf[idx++] = 0x01U; // Protocol version
  adv_buf[idx++] = g_app_cfg.device_id;
  adv_buf[idx++] = (uint8_t)(seq & 0xFFU);
  adv_buf[idx++] = (uint8_t)((seq >> 8) & 0xFFU);
  adv_buf[idx++] = (uint8_t)(t1_x100 & 0xFF);
  adv_buf[idx++] = (uint8_t)((t1_x100 >> 8) & 0xFF);
  adv_buf[idx++] = (uint8_t)(h1_x100 & 0xFFU);
  adv_buf[idx++] = (uint8_t)((h1_x100 >> 8) & 0xFFU);
  adv_buf[idx++] = (uint8_t)(t2_x100 & 0xFF);
  adv_buf[idx++] = (uint8_t)((t2_x100 >> 8) & 0xFF);
  adv_buf[idx++] = (uint8_t)(az_x100 & 0xFF);
  adv_buf[idx++] = (uint8_t)((az_x100 >> 8) & 0xFF);
  adv_buf[idx++] = (uint8_t)g_app_cfg.tx_power_1m;
  adv_buf[idx++] = status_mask;

  sl_bt_legacy_advertiser_set_data(adv_set_handle, 0, idx, adv_buf);
}
