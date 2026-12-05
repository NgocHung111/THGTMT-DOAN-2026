/***************************************************************************//**
 * @file
 * @brief Core application logic.
 *******************************************************************************
 * # License
 * <b>Copyright 2024 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/
#include "sl_bt_api.h"
#include "sl_main_init.h"
#include "app_assert.h"
#include "app.h"
#include "Driver/uart/uart.h"
#include "Driver/sensor1/sensor1.h"
#include "Driver/sensor2/sensor2.h"
#include "Driver/i2c/i2c.h"
#include "Driver/ble_adv/custom_adv.h"
#include "Driver/lcd/app_lcd.h"
#include "app_config.h"
#include "sl_sleeptimer.h"
#include "sl_power_manager.h"
#include "em_gpio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HB_PERIOD_MS    1000   // $HB every 1 s (PC reconnects after 3 s without one)
#define SENSOR2_ENABLED 1   // sensor2 = LSM6DS3 over SPI (USART2)

// The advertising set handle allocated from Bluetooth stack.
static uint8_t advertising_set_handle = 0xff;

static sl_sleeptimer_timer_handle_t heartbeat_timer;
static sl_sleeptimer_timer_handle_t sample_timer;
static volatile bool heartbeat_due = false;
static volatile bool sample_due = false;
static bool sample_timer_started = false;
// Settings changed by $SET from the PC (ranges: HuongDan/00_GIAO_UOC_CHUNG.md section 3).
static uint32_t period_ms = 2000;
static uint8_t  dev_id = 1;
static uint8_t  filter_mode = 0;    // 0 none, 1 moving average, 2 median
static uint8_t  fields = 0x0F;      // bit0 t1, bit1 h1, bit2 t2, bit3 h2
static uint32_t adv_int_ms = 100;
static int      tx_cal = -59;       // RSSI at 1 m, for the phone app

#define FILT_N 5                    // filter window (samples)
static float   hist[4][FILT_N];
static uint8_t hist_n[4], hist_i[4];

static char    rx_line[64];
static uint8_t rx_len;
static bool    rx_overflow;
static uint32_t seq = 0;
static int s1_start_r = -1;         // result of the last sensor1_start()
volatile int s1_last_r = 99;        // last sensor1 result, read it with the debugger
static float latest_t1, latest_h1, latest_t2, latest_angle_x, latest_angle_y;

// Runs in interrupt context: only set a flag and wake the main loop.
static void heartbeat_cb(sl_sleeptimer_timer_handle_t *h, void *data)
{
  (void)h;
  (void)data;
  heartbeat_due = true;
  app_proceed();
}

static void sample_cb(sl_sleeptimer_timer_handle_t *h, void *data)
{
  (void)h;
  (void)data;
  sample_due = true;
  app_proceed();
}

static sl_status_t start_sample_timer(uint32_t interval_ms)
{
  if (sample_timer_started) {
    sl_status_t status = sl_sleeptimer_stop_timer(&sample_timer);
    if (status != SL_STATUS_OK) {
      return status;
    }
    sample_timer_started = false;
  }

  sl_status_t status = sl_sleeptimer_start_periodic_timer_ms(&sample_timer,
                                                              interval_ms,
                                                              sample_cb,
                                                              NULL,
                                                              0,
                                                              0);
  if (status == SL_STATUS_OK) {
    sample_timer_started = true;
    sample_due = false;
  }
  return status;
}

// Value with 2 decimals without float printf ("nan" if missing).
static void fmt_x100(char *out, size_t n, float v)
{
  if (isnan(v)) {
    snprintf(out, n, "nan");
    return;
  }
  int x = (int)(v * 100.0f + (v < 0 ? -0.5f : 0.5f));
  snprintf(out, n, "%s%d.%02d", x < 0 ? "-" : "", abs(x) / 100, abs(x) % 100);
}

// Send "$BODY*CS\n", CS = XOR of every byte of BODY.
static void send_frame(const char *body)
{
  char buf[96];
  uint8_t cs = 0;
  for (const char *c = body; *c; c++) {
    cs ^= (uint8_t)*c;
  }
  snprintf(buf, sizeof buf, "$%s*%02X\n", body, cs);
  uart_send_string(buf);
}

// Keep the last FILT_N good samples of a channel, return the filtered value.
// nan is not stored, so one failed read does not poison the window.
static float filter_value(int ch, float v)
{
  if (isnan(v)) {
    return v;
  }
  hist[ch][hist_i[ch]] = v;
  hist_i[ch] = (uint8_t)((hist_i[ch] + 1) % FILT_N);
  if (hist_n[ch] < FILT_N) {
    hist_n[ch]++;
  }
  if (filter_mode == 0) {
    return v;
  }

  int n = hist_n[ch];
  float w[FILT_N];
  memcpy(w, hist[ch], sizeof w);    // order does not matter for mean/median
  if (filter_mode == 1) {
    float sum = 0;
    for (int i = 0; i < n; i++) {
      sum += w[i];
    }
    return sum / n;
  }
  for (int i = 1; i < n; i++) {     // insertion sort, n <= 5
    float x = w[i];
    int j = i - 1;
    while (j >= 0 && w[j] > x) {
      w[j + 1] = w[j];
      j--;
    }
    w[j + 1] = x;
  }
  return (n & 1) ? w[n / 2] : (w[n / 2 - 1] + w[n / 2]) / 2.0f;
}

// Put the latest values into the advertising packet (spec section 4).
// The set keeps the data, so restarting advertising later reuses it.
static void set_adv_data(float t1, float h1, float t2, float h2)
{
  if (advertising_set_handle == 0xff) {
    return;
  }
  th_adv_values_t v = { dev_id, (uint16_t)seq, t1, h1, t2, h2, (int8_t)tx_cal };
  uint8_t pkt[TH_ADV_MAX_LEN];
  uint8_t len = th_adv_build(pkt, &v);
  sl_status_t sc = sl_bt_legacy_advertiser_set_data(advertising_set_handle,
                                                    sl_bt_advertiser_advertising_data_packet,
                                                    len, pkt);
  app_assert_status(sc);
}

static void apply_adv_interval(void)
{
  if (advertising_set_handle == 0xff) {
    return;                         // not booted yet: the boot event uses adv_int_ms
  }
  uint32_t units = adv_int_ms * 8u / 5u;   // 0.625 ms units
  sl_bt_advertiser_stop(advertising_set_handle);
  sl_bt_advertiser_set_timing(advertising_set_handle, units, units, 0, 0);
  sl_bt_legacy_advertiser_start(advertising_set_handle, sl_bt_legacy_advertiser_connectable);
}

// One received line "$BODY*CS" -> ACK / NAK / CFG. Lines not starting with '$' are ignored.
static void handle_line(char *line)
{
  char *star = strrchr(line, '*');
  if (line[0] != '$' || star == NULL) {
    return;
  }
  *star = '\0';
  const char *body = line + 1;
  const char *cs_txt = star + 1;

  uint8_t cs = 0;
  for (const char *c = body; *c; c++) {
    cs ^= (uint8_t)*c;
  }
  char *end;
  unsigned long got = strtoul(cs_txt, &end, 16);
  if (strlen(cs_txt) != 2 || *end != '\0' || got != cs) {
    send_frame("NAK,CRC");
    return;
  }

  if (strcmp(body, "GET") == 0) {
    char cfg[64];
    snprintf(cfg, sizeof cfg, "CFG,%u,%lu,%u,%lu,%d", dev_id, (unsigned long)period_ms,
             filter_mode, (unsigned long)adv_int_ms, tx_cal);
    send_frame(cfg);
    return;
  }

  char key[8], extra;
  long v;
  if (sscanf(body, "SET,%7[A-Z],%ld%c", key, &v, &extra) != 2) {   // extra: reject trailing junk
    send_frame("NAK,ARG");
    return;
  }
  if (strcmp(key, "PERIOD") == 0 && v >= 2000 && v <= 3600000) {
    uint32_t requested_period_ms = (uint32_t)v;
    uint32_t previous_period_ms = period_ms;
    sl_status_t timer_status = start_sample_timer(requested_period_ms);
    if (timer_status != SL_STATUS_OK) {
      if (!sample_timer_started) {
        app_assert_status(start_sample_timer(previous_period_ms));
      }
      send_frame("NAK,TIMER");
      return;
    }
    period_ms = requested_period_ms;
  } else if (strcmp(key, "FILTER") == 0 && v >= 0 && v <= 2) {
    if (filter_mode != (uint8_t)v) {
      memset(hist_n, 0, sizeof hist_n);
      memset(hist_i, 0, sizeof hist_i);
    }
    filter_mode = (uint8_t)v;
  } else if (strcmp(key, "FIELDS") == 0 && v >= 0 && v <= 15) {
    fields = (uint8_t)v;
  } else if (strcmp(key, "ADVINT") == 0 && v >= 20 && v <= 10000) {
    adv_int_ms = (uint32_t)v;
    apply_adv_interval();
  } else if (strcmp(key, "DEVID") == 0 && v >= 1 && v <= 255) {
    dev_id = (uint8_t)v;
  } else if (strcmp(key, "TXCAL") == 0 && v >= -100 && v <= 0) {
    tx_cal = (int)v;
  } else {
    send_frame("NAK,ARG");
    return;
  }
  // Keep the setting across resets (NVM3).
  g_app_cfg = (app_config_t){ period_ms, filter_mode, fields, adv_int_ms, dev_id, (int8_t)tx_cal };
  (void)app_config_save();
  memlcd_app_update(latest_t1, latest_h1, latest_t2,
                    latest_angle_x, latest_angle_y, period_ms);
  send_frame("ACK,SET");
}

// Drain the UART RX buffer into lines.
static void poll_rx(void)
{
  while (uart_recv_ready()) {
    char c = (char)uart_recv_byte();
    if (c == '\n') {
      rx_line[rx_len] = '\0';
      if (!rx_overflow) {
        handle_line(rx_line);
      }
      rx_len = 0;
      rx_overflow = false;
    } else if (c != '\r') {
      if (rx_len < sizeof rx_line - 1) {
        rx_line[rx_len++] = c;
      } else {
        rx_overflow = true;         // too long: drop the whole line
      }
    }
  }
}

// RX interrupt saw a full line: wake the main loop.
void uart_rx_line_hook(void)
{
  app_proceed();
}

static void send_data(float t1, float h1, float t2, float h2)
{
  float v[4] = { t1, h1, t2, h2 };
  for (int i = 0; i < 4; i++) {
    v[i] = filter_value(i, v[i]);
    if (!(fields & (1u << i))) {
      v[i] = NAN;                   // field turned off by $SET,FIELDS
    }
  }
  t1 = v[0]; h1 = v[1]; t2 = v[2]; h2 = v[3];

  char body[80], a[12], b[12], c[12], d[12];
  fmt_x100(a, sizeof a, t1);
  fmt_x100(b, sizeof b, h1);
  fmt_x100(c, sizeof c, t2);
  fmt_x100(d, sizeof d, h2);
  snprintf(body, sizeof body, "DATA,%u,%lu,%s,%s,%s,%s,%lu",
           dev_id, (unsigned long)++seq, a, b, c, d, (unsigned long)period_ms);
  send_frame(body);
  set_adv_data(t1, h1, t2, h2);
}

// Wiring diagnostics, printed once at boot as plain text (the PC app ignores these lines).
// Set to 0 once the sensors work.
#define DIAG_AT_BOOT 1
static void diag_buses(void)
{
  char line[96];
  uart_send_string("\r\n=== CHAN DOAN BUS ===\r\n");

  i2c_init();
  // I2C idle: both lines must read 1 (pull-ups). 0 = shorted to GND or sensor unpowered.
  int scl = (int)GPIO_PinInGet(gpioPortB, 0);
  int sda = (int)GPIO_PinInGet(gpioPortB, 1);
  snprintf(line, sizeof line, "I2C idle: SCL(PB00/EXP7)=%d SDA(PB01/EXP9)=%d %s\r\n", scl, sda,
           (scl && sda) ? "OK" : "<- bi keo xuong GND / sensor mat nguon");
  uart_send_string(line);

  if (scl && sda) {
    int found = 0;
    for (uint8_t a = 0x08; a <= 0x77; a++) {
      uint8_t b;
      if (i2c_read(a, &b, 1) == i2cTransferDone) {
        snprintf(line, sizeof line, "I2C: thiet bi tai 0x%02X%s\r\n", a, a == 0x38 ? " (AHT20)" : "");
        uart_send_string(line);
        found++;
      }
    }
    if (found == 0) {
      uart_send_string("I2C: khong co thiet bi nao tra ACK (kiem tra nguon, SCL/SDA dao, day dut)\r\n");
    }
  }

  // LSM6DS3 over SPI: raw WHO_AM_I (0x69 LSM6DS3, 0x6A LSM6DS3TR-C, 0xFF nothing on MISO).
  uint8_t who = 0;
  int r = sensor2_who_am_i_raw(&who);
  snprintf(line, sizeof line, "LSM6DS3 WHO_AM_I: r=%d raw=0x%02X %s\r\n", r, who,
           (r == 0 && who == 0x69) ? "OK" : "<- kiem tra nguon, SDO->EXP6, CS->EXP11");
  uart_send_string(line);
  uart_send_string("=====================\r\n\r\n");
}

// Application Init.
void app_init(void)
{
  // USART0 stops in EM2, so stay in EM1 or PC commands are lost.
  sl_power_manager_add_em_requirement(SL_POWER_MANAGER_EM1);
  uart_init(115200, 8, 'N', 2, 16);   // 115200 8N1 (stop bits in halves), 16x oversampling
#if DIAG_AT_BOOT
  diag_buses();
#endif

  // Settings saved by $SET (defaults on first boot or if NVM3 fails).
  (void)app_config_init();
  period_ms   = g_app_cfg.sample_period_ms;
  filter_mode = g_app_cfg.filter_mode;
  fields      = g_app_cfg.fields_mask;
  adv_int_ms  = g_app_cfg.adv_interval_ms;
  dev_id      = g_app_cfg.device_id;
  tx_cal      = g_app_cfg.tx_power_1m;

  // Init errors show up later as nan in $DATA; no free-text lines (the PC drops them as bad frames).
  (void)sensor1_init();
#if SENSOR2_ENABLED
  (void)sensor2_init();
#endif

  latest_t1 = latest_h1 = latest_t2 = NAN;
  latest_angle_x = latest_angle_y = NAN;

  // AHT20 needs 80 ms per measurement: start now, read on a later sample, start again.
  s1_start_r = sensor1_start();

  memlcd_app_init();
  memlcd_app_update(latest_t1, latest_h1, latest_t2,
                    latest_angle_x, latest_angle_y, period_ms);

  app_assert_status(sl_sleeptimer_start_periodic_timer_ms(&heartbeat_timer,
                                                          HB_PERIOD_MS,
                                                          heartbeat_cb,
                                                          NULL,
                                                          0,
                                                          0));
  app_assert_status(start_sample_timer(period_ms));
}

// Application Process Action.
void app_process_action(void)
{
  if (app_is_process_required()) {
    poll_rx();
    if (heartbeat_due) {
      heartbeat_due = false;
      send_frame("HB");
    }

    if (sample_due) {
      sample_due = false;
      float t1 = NAN, h1 = NAN, t2 = NAN, h2 = NAN;
      float angle_x = NAN, angle_y = NAN;

      s1_last_r = (s1_start_r != 0) ? s1_start_r : sensor1_read(&t1, &h1);
      if (s1_last_r != 0) {
        t1 = h1 = NAN;
      }
      s1_start_r = sensor1_start();
#if SENSOR2_ENABLED
      lsm6ds3_imu_t imu;
      if (sensor2_read_imu(&imu) != 0) {
        t2 = h2 = angle_x = angle_y = NAN;
      } else {
        t2 = imu.temp_c;
        h2 = NAN;
        angle_x = imu.angle_x_deg;
        angle_y = imu.angle_y_deg;
      }
#endif
      latest_t1 = t1;
      latest_h1 = h1;
      latest_t2 = t2;
      latest_angle_x = angle_x;
      latest_angle_y = angle_y;

      send_data(t1, h1, t2, h2);
      memlcd_app_update(t1, h1, t2, angle_x, angle_y, period_ms);
    }
  }
}

/**************************************************************************//**
 * Bluetooth stack event handler.
 * This overrides the default weak implementation.
 *
 * @param[in] evt Event coming from the Bluetooth stack.
 *****************************************************************************/
void sl_bt_on_event(sl_bt_msg_t *evt)
{
  sl_status_t sc;

  switch (SL_BT_MSG_ID(evt->header)) {
    // -------------------------------
    // This event indicates the device has started and the radio is ready.
    // Do not call any stack command before receiving this boot event!
    case sl_bt_evt_system_boot_id:
      // Create an advertising set.
      sc = sl_bt_advertiser_create_set(&advertising_set_handle);
      app_assert_status(sc);

      // Our own packet (name TH-n + sensor data); no measurement yet, so all values missing.
      set_adv_data(NAN, NAN, NAN, NAN);

      // Advertising interval from $SET,ADVINT (default 100 ms).
      sc = sl_bt_advertiser_set_timing(
        advertising_set_handle,
        adv_int_ms * 8u / 5u, // min. adv. interval (0.625 ms units), $SET,ADVINT
        adv_int_ms * 8u / 5u, // max. adv. interval
        0,   // adv. duration
        0);  // max. num. adv. events
      app_assert_status(sc);
      // Start advertising and enable connections.
      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_legacy_advertiser_connectable);
      app_assert_status(sc);
      break;

    // -------------------------------
    // This event indicates that a new connection was opened.
    case sl_bt_evt_connection_opened_id:
      break;

    // -------------------------------
    // This event indicates that a connection was closed.
    case sl_bt_evt_connection_closed_id:
      // Restart advertising after client has disconnected (keeps the last data set).
      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_legacy_advertiser_connectable);
      app_assert_status(sc);
      break;

    ///////////////////////////////////////////////////////////////////////////
    // Add additional event handlers here as your application requires!      //
    ///////////////////////////////////////////////////////////////////////////

    // -------------------------------
    // Default event handler.
    default:
      break;
  }
}
