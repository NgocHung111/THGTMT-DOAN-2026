#ifndef BLE_ADV_H
#define BLE_ADV_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void ble_adv_init(void);
void ble_adv_update(uint32_t seq, float t1, float h1, float t2, float az2, uint8_t status_mask);
void ble_adv_restart_with_interval(uint32_t interval_ms);

#ifdef __cplusplus
}
#endif

#endif // BLE_ADV_H
