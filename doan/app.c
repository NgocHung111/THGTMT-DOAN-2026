/***************************************************************************//**
 * @file
 * @brief Core application logic.
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 ******************************************************************************/
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app_assert.h"
#include "app.h"
#include "aht20.h"
#include "app_lcd.h"
#include "lsm6ds3.h"
#include "sl_bluetooth.h"
#include "sl_sleeptimer.h"
#include "spi.h"
#include "uart_protocol.h"

#define APP_SAMPLE_PERIOD_DEFAULT_MS 1000U
#define APP_SAMPLE_PERIOD_MIN_MS     1000U
#define APP_SAMPLE_PERIOD_MAX_MS     3600000U
#define APP_ADV_INTERVAL_DEFAULT_MS  100U
#define APP_ADV_INTERVAL_MIN_MS      20U
#define APP_ADV_INTERVAL_MAX_MS      10000U
#define APP_HEARTBEAT_PERIOD_MS      1000U
#define APP_IMU_SAMPLE_PERIOD_MS     250U
#define APP_LCD_REFRESH_PERIOD_MS    250U
#define APP_FILTER_WINDOW            3U
#define APP_DEVICE_ID                1U
#define APP_TXCAL_DBM                (-59)
#define APP_ADV_DATA_LENGTH          27U
#define SENSOR_INVALID_TEMP          0x7FFFU
#define SENSOR_INVALID_HUMIDITY      0xFFFFU
#define LSM6DS3_TEMP_MIN_CENTI_C     (-4000)
#define LSM6DS3_TEMP_MAX_CENTI_C     8500

static uint8_t advertising_set_handle = 0xFFU;
static bool advertising_set_ready;
static bool advertising_active;
static bool bluetooth_connected;
static bool aht20_ready;
static bool lsm6ds3_ready;
static bool aht20_measurement_pending;
static bool app_lcd_ready;
static bool lsm6ds3_sample_valid;
static bool temperature_valid;
static bool humidity_valid;
static bool lsm6ds3_temperature_valid;
static bool uart_error;
static int16_t temperature_centi_c = (int16_t)SENSOR_INVALID_TEMP;
static uint16_t humidity_centi_percent = SENSOR_INVALID_HUMIDITY;
static int16_t lsm6ds3_temperature_centi_c = (int16_t)SENSOR_INVALID_TEMP;
static lsm6ds3_sample_t lsm6ds3_latest_sample = { 0 };
static uint16_t data_sequence;
static uint32_t sample_period_ms = APP_SAMPLE_PERIOD_DEFAULT_MS;
static uint16_t advertising_interval_ms = APP_ADV_INTERVAL_DEFAULT_MS;
static uint8_t filter_mode;
static uint32_t last_aht20_tick;
static uint32_t last_imu_tick;
static uint32_t last_heartbeat_tick;
static uint32_t last_lcd_tick;
static uint32_t aht20_ready_tick;
static uint8_t aht20_busy_retries;
static int32_t temperature_history[APP_FILTER_WINDOW];
static int32_t humidity_history[APP_FILTER_WINDOW];
static int32_t lsm_temperature_history[APP_FILTER_WINDOW];
static uint8_t temperature_history_count;
static uint8_t humidity_history_count;
static uint8_t lsm_temperature_history_count;
static uint8_t temperature_history_next;
static uint8_t humidity_history_next;
static uint8_t lsm_temperature_history_next;

static uint16_t advertising_interval_to_units(uint32_t interval_ms)
{
  return (uint16_t)((interval_ms * 16U + 5U) / 10U);
}

static uint16_t advertising_units_to_interval_ms(uint16_t interval_units)
{
  return (uint16_t)(((uint32_t)interval_units * 10U + 8U) / 16U);
}

static void write_le16(uint8_t *destination, uint16_t value)
{
  destination[0] = (uint8_t)(value & 0xFFU);
  destination[1] = (uint8_t)(value >> 8);
}

static sl_status_t set_advertising_data(void)
{
  uint8_t data[APP_ADV_DATA_LENGTH] = {
    0x02U, 0x01U, 0x06U,
    0x05U, 0x09U, 'T', 'H', '-', '1',
    0x11U, 0xFFU, 0xFFU, 0xFFU,
    0x01U, APP_DEVICE_ID,
    (uint8_t)(data_sequence & 0xFFU),
    (uint8_t)(data_sequence >> 8),
    0U, 0U, 0U, 0U, 0U, 0U, 0xFFU, 0xFFU,
    (uint8_t)APP_TXCAL_DBM,
    (uint8_t)((temperature_valid && humidity_valid ? 0x01U : 0U)
              | (lsm6ds3_temperature_valid ? 0x02U : 0U))
  };
  uint16_t temperature = temperature_valid
                         ? (uint16_t)temperature_centi_c
                         : SENSOR_INVALID_TEMP;
  uint16_t humidity = humidity_valid
                      ? humidity_centi_percent
                      : SENSOR_INVALID_HUMIDITY;
  uint16_t imu_temperature = lsm6ds3_temperature_valid
                             ? (uint16_t)lsm6ds3_temperature_centi_c
                             : SENSOR_INVALID_TEMP;

  write_le16(&data[17], temperature);
  write_le16(&data[19], humidity);
  write_le16(&data[21], imu_temperature);

  return sl_bt_legacy_advertiser_set_data(
    advertising_set_handle,
    sl_bt_advertiser_advertising_data_packet,
    (uint8_t)sizeof(data),
    data);
}

static void refresh_advertising_data(void)
{
  if (!advertising_active) {
    return;
  }

  app_assert_status(sl_bt_advertiser_stop(advertising_set_handle));
  advertising_active = false;
  app_assert_status(set_advertising_data());
  app_assert_status(sl_bt_legacy_advertiser_start(
    advertising_set_handle,
    sl_bt_legacy_advertiser_connectable));
  advertising_active = true;
}

static bool apply_advertising_interval(uint32_t requested_interval_ms)
{
  uint16_t interval_units = advertising_interval_to_units(
    requested_interval_ms);
  uint16_t actual_interval_ms = advertising_units_to_interval_ms(
    interval_units);
  bool restart_advertising = advertising_active;
  sl_status_t status;

  if (!advertising_set_ready) {
    advertising_interval_ms = actual_interval_ms;
    return true;
  }

  if (restart_advertising) {
    status = sl_bt_advertiser_stop(advertising_set_handle);
    if (status != SL_STATUS_OK) {
      return false;
    }
    advertising_active = false;
  }

  status = sl_bt_advertiser_set_timing(advertising_set_handle,
                                       interval_units,
                                       interval_units,
                                       0U,
                                       0U);
  if (status != SL_STATUS_OK) {
    if (restart_advertising
        && (sl_bt_legacy_advertiser_start(
              advertising_set_handle,
              sl_bt_legacy_advertiser_connectable) == SL_STATUS_OK)) {
      advertising_active = true;
    }
    return false;
  }

  advertising_interval_ms = actual_interval_ms;
  if (restart_advertising) {
    status = sl_bt_legacy_advertiser_start(
      advertising_set_handle,
      sl_bt_legacy_advertiser_connectable);
    if (status != SL_STATUS_OK) {
      return false;
    }
    advertising_active = true;
  }

  return true;
}

static int32_t filter_sample(int32_t value,
                             int32_t history[APP_FILTER_WINDOW],
                             uint8_t *history_count,
                             uint8_t *history_next)
{
  int32_t ordered[APP_FILTER_WINDOW];
  int32_t sum = 0;
  uint8_t index;
  uint8_t inner;

  history[*history_next] = value;
  *history_next = (uint8_t)((*history_next + 1U) % APP_FILTER_WINDOW);
  if (*history_count < APP_FILTER_WINDOW) {
    (*history_count)++;
  }

  if (filter_mode == 0U) {
    return value;
  }

  for (index = 0U; index < *history_count; index++) {
    ordered[index] = history[index];
    sum += history[index];
  }

  if (filter_mode == 1U) {
    return sum / *history_count;
  }

  for (index = 0U; index < *history_count; index++) {
    for (inner = (uint8_t)(index + 1U);
         inner < *history_count;
         inner++) {
      if (ordered[inner] < ordered[index]) {
        int32_t value_swap = ordered[index];
        ordered[index] = ordered[inner];
        ordered[inner] = value_swap;
      }
    }
  }

  return ordered[*history_count / 2U];
}

static void reset_filter_history(void)
{
  temperature_history_count = 0U;
  humidity_history_count = 0U;
  lsm_temperature_history_count = 0U;
  temperature_history_next = 0U;
  humidity_history_next = 0U;
  lsm_temperature_history_next = 0U;
}

static void send_frame(const char *body)
{
  uart_error = uart_protocol_send_frame(body) != SL_STATUS_OK;
}

static void format_centi_value(char *buffer,
                               size_t buffer_size,
                               bool valid,
                               int32_t value)
{
  uint32_t magnitude;

  if (!valid) {
    (void)snprintf(buffer, buffer_size, "nan");
    return;
  }

  magnitude = (value < 0) ? (uint32_t)(-(int64_t)value) : (uint32_t)value;
  (void)snprintf(buffer,
                 buffer_size,
                 "%s%lu.%02lu",
                 (value < 0) ? "-" : "",
                 (unsigned long)(magnitude / 100U),
                 (unsigned long)(magnitude % 100U));
}

static void send_data_frame(void)
{
  char temperature[16];
  char humidity[16];
  char imu_temperature[16];
  char body[96];
  int length;

  format_centi_value(temperature,
                     sizeof(temperature),
                     temperature_valid,
                     temperature_centi_c);
  format_centi_value(humidity,
                     sizeof(humidity),
                     humidity_valid,
                     humidity_centi_percent);
  format_centi_value(imu_temperature,
                     sizeof(imu_temperature),
                     lsm6ds3_temperature_valid,
                     lsm6ds3_temperature_centi_c);

  length = snprintf(body,
                    sizeof(body),
                    "DATA,%u,%u,%s,%s,%s,nan,%lu",
                    (unsigned int)APP_DEVICE_ID,
                    (unsigned int)data_sequence,
                    temperature,
                    humidity,
                    imu_temperature,
                    (unsigned long)sample_period_ms);
  if ((length < 0) || ((size_t)length >= sizeof(body))) {
    uart_error = true;
    return;
  }

  send_frame(body);
}

static void sample_imu(void)
{
  lsm6ds3_sample_t sample = { 0 };
  int32_t temperature;

  lsm6ds3_temperature_valid = false;
  lsm6ds3_sample_valid = false;
  lsm6ds3_temperature_centi_c = (int16_t)SENSOR_INVALID_TEMP;
  if (!lsm6ds3_ready || !lsm6ds3_read(&sample)) {
    return;
  }

  temperature = 2500 + ((int32_t)sample.temperature_raw * 100) / 16;
  if ((temperature < LSM6DS3_TEMP_MIN_CENTI_C)
      || (temperature > LSM6DS3_TEMP_MAX_CENTI_C)) {
    return;
  }

  temperature = filter_sample(temperature,
                              lsm_temperature_history,
                              &lsm_temperature_history_count,
                              &lsm_temperature_history_next);
  lsm6ds3_temperature_centi_c = (int16_t)temperature;
  lsm6ds3_temperature_valid = true;
  lsm6ds3_latest_sample = sample;
  lsm6ds3_sample_valid = true;
}

static void start_aht20_sample(uint32_t now)
{
  aht20_measurement_pending = aht20_ready && aht20_start_measurement();
  aht20_busy_retries = 0U;
  aht20_ready_tick = now + sl_sleeptimer_ms_to_tick(80U);
}

static void finish_sensor_sample(void)
{
  aht20_read_result_t result = AHT20_READ_ERROR;

  if (aht20_measurement_pending) {
    result = aht20_read_result(&temperature_centi_c,
                               &humidity_centi_percent);
  }

  if ((result == AHT20_READ_BUSY) && (aht20_busy_retries < 5U)) {
    aht20_busy_retries++;
    aht20_ready_tick = sl_sleeptimer_get_tick_count()
                       + sl_sleeptimer_ms_to_tick(10U);
    return;
  }

  temperature_valid = (result == AHT20_READ_READY);
  humidity_valid = temperature_valid;
  if (temperature_valid) {
    temperature_centi_c = (int16_t)filter_sample(
      temperature_centi_c,
      temperature_history,
      &temperature_history_count,
      &temperature_history_next);
    humidity_centi_percent = (uint16_t)filter_sample(
      humidity_centi_percent,
      humidity_history,
      &humidity_history_count,
      &humidity_history_next);
  } else {
    temperature_centi_c = (int16_t)SENSOR_INVALID_TEMP;
    humidity_centi_percent = SENSOR_INVALID_HUMIDITY;
  }

  aht20_measurement_pending = false;
  data_sequence++;
  send_data_frame();
  refresh_advertising_data();
}

static sl_status_t send_configuration(void)
{
  char body[64];
  int length = snprintf(body,
                        sizeof(body),
                        "CFG,%u,%lu,%u,%u,%d",
                        (unsigned int)APP_DEVICE_ID,
                        (unsigned long)sample_period_ms,
                        (unsigned int)filter_mode,
                        (unsigned int)advertising_interval_ms,
                        APP_TXCAL_DBM);

  if ((length < 0) || ((size_t)length >= sizeof(body))) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  return uart_protocol_send_frame(body);
}

static bool parse_uint32(const char *text, uint32_t *value)
{
  uint32_t result = 0U;

  if ((text == NULL) || (*text == '\0') || (value == NULL)) {
    return false;
  }

  while (*text != '\0') {
    uint32_t digit;

    if ((*text < '0') || (*text > '9')) {
      return false;
    }
    digit = (uint32_t)(*text - '0');
    if (result > (UINT32_MAX - digit) / 10U) {
      return false;
    }
    result = result * 10U + digit;
    text++;
  }

  *value = result;
  return true;
}

static sl_status_t acknowledge_configuration(void)
{
  sl_status_t status = uart_protocol_send_frame("ACK,SET");

  if (status != SL_STATUS_OK) {
    uart_error = true;
    return status;
  }

  status = send_configuration();
  uart_error = (status != SL_STATUS_OK);
  return status;
}

static sl_status_t handle_uart_command(char *body)
{
  char *first_separator;
  char *second_separator;
  char *value_text;
  uint32_t value;
  uint32_t now;

  if (strcmp(body, "GET") == 0) {
    sl_status_t status = send_configuration();
    uart_error = (status != SL_STATUS_OK);
    return status;
  }

  first_separator = strchr(body, ',');
  if (first_separator == NULL) {
    send_frame("NAK,CMD");
    return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
  }
  *first_separator = '\0';
  second_separator = strchr(first_separator + 1, ',');
  if ((strcmp(body, "SET") != 0) || (second_separator == NULL)) {
    send_frame("NAK,CMD");
    return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
  }
  *second_separator = '\0';
  value_text = second_separator + 1;
  if ((strchr(value_text, ',') != NULL)
      || !parse_uint32(value_text, &value)) {
    send_frame("NAK,ARG");
    return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
  }

  if (strcmp(first_separator + 1, "PERIOD") == 0) {
    if ((value < APP_SAMPLE_PERIOD_MIN_MS)
        || (value > APP_SAMPLE_PERIOD_MAX_MS)) {
      send_frame("NAK,ARG");
      return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
    }

    sample_period_ms = value;
    now = sl_sleeptimer_get_tick_count();
    last_aht20_tick = now - sl_sleeptimer_ms_to_tick(sample_period_ms);
    last_imu_tick = now - sl_sleeptimer_ms_to_tick(
      APP_IMU_SAMPLE_PERIOD_MS);
  } else if (strcmp(first_separator + 1, "FILTER") == 0) {
    if (value > 2U) {
      send_frame("NAK,ARG");
      return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
    }

    filter_mode = (uint8_t)value;
    reset_filter_history();
  } else if (strcmp(first_separator + 1, "ADVINT") == 0) {
    if ((value < APP_ADV_INTERVAL_MIN_MS)
        || (value > APP_ADV_INTERVAL_MAX_MS)) {
      send_frame("NAK,ARG");
      return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
    }
    if (!apply_advertising_interval(value)) {
      send_frame("NAK,BLE");
      return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
    }
  } else {
    send_frame("NAK,CMD");
    return uart_error ? SL_STATUS_TRANSMIT : SL_STATUS_OK;
  }

  return acknowledge_configuration();
}

SL_WEAK void app_init(void)
{
  uint32_t now;
  uint8_t lsm6ds3_who_am_i;
  lsm6ds3_init_result_t lsm6ds3_init_result;

  uart_protocol_init();
  spi_init();
  app_lcd_ready = app_lcd_init();
  if (!app_lcd_ready) {
    send_frame("ERR,LCD");
  }

  aht20_ready = aht20_init();
  lsm6ds3_init_result = lsm6ds3_init(&lsm6ds3_who_am_i);
  lsm6ds3_ready = (lsm6ds3_init_result == LSM6DS3_INIT_OK);

  if (!aht20_ready) {
    send_frame("ERR,AHT20");
  }
  if (!lsm6ds3_ready) {
    send_frame("ERR,LSM6DS3");
    if (lsm6ds3_init_result == LSM6DS3_INIT_SPI_READ_ERROR) {
      send_frame("DBG,LSM6DS3,SPI_READ");
    } else if (lsm6ds3_init_result == LSM6DS3_INIT_ID_MISMATCH) {
      char diagnostic[32];
      (void)snprintf(diagnostic,
                     sizeof(diagnostic),
                     "DBG,LSM6DS3,WHO,%02X",
                     (unsigned int)lsm6ds3_who_am_i);
      send_frame(diagnostic);
    } else {
      send_frame("DBG,LSM6DS3,CONFIG");
    }
  }

  now = sl_sleeptimer_get_tick_count();
  last_aht20_tick = now - sl_sleeptimer_ms_to_tick(sample_period_ms);
  last_imu_tick = now - sl_sleeptimer_ms_to_tick(
    APP_IMU_SAMPLE_PERIOD_MS);
  last_lcd_tick = now - sl_sleeptimer_ms_to_tick(
    APP_LCD_REFRESH_PERIOD_MS);
  last_heartbeat_tick = now - sl_sleeptimer_ms_to_tick(
    APP_HEARTBEAT_PERIOD_MS);
}

SL_WEAK void app_process_action(void)
{
  uint32_t now;
  sl_status_t uart_status;

  uart_status = uart_protocol_process_action(handle_uart_command);
  if (uart_status != SL_STATUS_OK) {
    uart_error = true;
  }

  now = sl_sleeptimer_get_tick_count();
  if ((uint32_t)(now - last_imu_tick)
      >= sl_sleeptimer_ms_to_tick(APP_IMU_SAMPLE_PERIOD_MS)) {
    last_imu_tick = now;
    sample_imu();
  }

  if ((uint32_t)(now - last_aht20_tick)
      >= sl_sleeptimer_ms_to_tick(sample_period_ms)) {
    last_aht20_tick = now;
    if (!aht20_measurement_pending) {
      start_aht20_sample(now);
      if (!aht20_measurement_pending) {
        finish_sensor_sample();
      }
    }
  }

  if (aht20_measurement_pending
      && ((int32_t)(now - aht20_ready_tick) >= 0)) {
    finish_sensor_sample();
  }

  if (app_lcd_ready
      && ((uint32_t)(now - last_lcd_tick)
          >= sl_sleeptimer_ms_to_tick(APP_LCD_REFRESH_PERIOD_MS))) {
    last_lcd_tick = now;
    if (!app_lcd_render(temperature_valid,
                        temperature_centi_c,
                        humidity_centi_percent,
                        lsm6ds3_sample_valid,
                        &lsm6ds3_latest_sample)) {
      app_lcd_ready = false;
      send_frame("ERR,LCD_UPDATE");
    }
  }

  if ((uint32_t)(now - last_heartbeat_tick)
      >= sl_sleeptimer_ms_to_tick(APP_HEARTBEAT_PERIOD_MS)) {
    last_heartbeat_tick = now;
    send_frame("HB");
  }
}

void sl_bt_on_event(sl_bt_msg_t *evt)
{
  sl_status_t status;

  switch (SL_BT_MSG_ID(evt->header)) {
    case sl_bt_evt_system_boot_id:
      status = sl_bt_advertiser_create_set(&advertising_set_handle);
      app_assert_status(status);
      advertising_set_ready = true;

      app_assert_status(set_advertising_data());
      status = sl_bt_advertiser_set_timing(
        advertising_set_handle,
        advertising_interval_to_units(advertising_interval_ms),
        advertising_interval_to_units(advertising_interval_ms),
        0U,
        0U);
      app_assert_status(status);
      status = sl_bt_legacy_advertiser_start(
        advertising_set_handle,
        sl_bt_legacy_advertiser_connectable);
      app_assert_status(status);
      advertising_active = true;
      break;

    case sl_bt_evt_connection_opened_id:
      advertising_active = false;
      bluetooth_connected = true;
      break;

    case sl_bt_evt_connection_closed_id:
      bluetooth_connected = false;
      app_assert_status(set_advertising_data());
      status = sl_bt_legacy_advertiser_start(
        advertising_set_handle,
        sl_bt_legacy_advertiser_connectable);
      app_assert_status(status);
      advertising_active = true;
      break;

    default:
      break;
  }
}
