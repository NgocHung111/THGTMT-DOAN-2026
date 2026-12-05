#include "uart_proto.h"
#include "app_config.h"
#include "ble_adv.h"
#include "sl_iostream.h"
#include "sl_iostream_handles.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define RX_LINE_MAX 128

static char rx_line[RX_LINE_MAX];
static uint8_t rx_pos = 0;

static uint8_t calc_nmea_cs(const char *s, size_t len)
{
  uint8_t cs = 0;
  for (size_t i = 0; i < len; i++) {
    cs ^= (uint8_t)s[i];
  }
  return cs;
}

static void uart_send_framed(const char *payload)
{
  uint8_t cs = calc_nmea_cs(payload, strlen(payload));
  char out[160];
  int n = snprintf(out, sizeof(out), "$%s*%02X\r\n", payload, cs);
  if (n > 0) {
    sl_iostream_write(sl_iostream_vcom_handle, out, (size_t)n);
  }
}

void uart_proto_send_data(uint32_t seq, float t1, float h1, float t2, float az2, uint32_t uptime_ms)
{
  char payload[128];
  snprintf(payload, sizeof(payload), "DATA,%lu,%.2f,%.2f,%.2f,%.3f,%lu",
           (unsigned long)seq, (double)t1, (double)h1, (double)t2, (double)az2,
           (unsigned long)uptime_ms);
  uart_send_framed(payload);
}

void uart_proto_send_heartbeat(void)
{
  uart_send_framed("HB");
}

static void process_command_line(char *line)
{
  if (line[0] != '$') {
    return;
  }
  char *star = strchr(line, '*');
  if (star == NULL || strlen(star + 1) < 2) {
    uart_send_framed("NAK,FMT");
    return;
  }

  *star = '\0';
  uint8_t rx_cs = (uint8_t)strtol(star + 1, NULL, 16);
  uint8_t calc_cs = calc_nmea_cs(line + 1, strlen(line + 1));
  if (rx_cs != calc_cs) {
    uart_send_framed("NAK,CRC");
    return;
  }

  // Vi du: SET,PERIOD,2000 hoac GET
  char *cmd = strtok(line + 1, ",");
  if (cmd == NULL) {
    uart_send_framed("NAK,CMD");
    return;
  }

  if (strcmp(cmd, "GET") == 0) {
    char resp[128];
    snprintf(resp, sizeof(resp), "CFG,%lu,%u,%u,%lu,%u,%d",
             (unsigned long)g_app_cfg.sample_period_ms,
             g_app_cfg.filter_mode,
             g_app_cfg.fields_mask,
             (unsigned long)g_app_cfg.adv_interval_ms,
             g_app_cfg.device_id,
             g_app_cfg.tx_power_1m);
    uart_send_framed(resp);
    return;
  }

  if (strcmp(cmd, "SET") == 0) {
    char *key = strtok(NULL, ",");
    char *val = strtok(NULL, ",");
    if (key == NULL || val == NULL) {
      uart_send_framed("NAK,ARG");
      return;
    }

    if (strcmp(key, "PERIOD") == 0) {
      uint32_t p = (uint32_t)strtoul(val, NULL, 10);
      if (p >= 200U && p <= 60000U) {
        g_app_cfg.sample_period_ms = p;
        app_config_save();
        uart_send_framed("ACK,PERIOD");
        return;
      }
    } else if (strcmp(key, "FILTER") == 0) {
      uint8_t m = (uint8_t)atoi(val);
      if (m <= FILTER_MEDIAN) {
        g_app_cfg.filter_mode = m;
        app_config_save();
        uart_send_framed("ACK,FILTER");
        return;
      }
    } else if (strcmp(key, "FIELDS") == 0) {
      g_app_cfg.fields_mask = (uint8_t)strtoul(val, NULL, 0);
      app_config_save();
      uart_send_framed("ACK,FIELDS");
      return;
    } else if (strcmp(key, "ADVINT") == 0) {
      uint32_t adv = (uint32_t)strtoul(val, NULL, 10);
      if (adv >= 100U && adv <= 10000U) {
        g_app_cfg.adv_interval_ms = adv;
        app_config_save();
        ble_adv_restart_with_interval(adv);
        uart_send_framed("ACK,ADVINT");
        return;
      }
    } else if (strcmp(key, "DEVID") == 0) {
      g_app_cfg.device_id = (uint8_t)atoi(val);
      app_config_save();
      uart_send_framed("ACK,DEVID");
      return;
    } else if (strcmp(key, "TXCAL") == 0) {
      g_app_cfg.tx_power_1m = (int8_t)atoi(val);
      app_config_save();
      uart_send_framed("ACK,TXCAL");
      return;
    }
  }

  uart_send_framed("NAK,VAL");
}

void uart_proto_init(void)
{
  rx_pos = 0;
  memset(rx_line, 0, sizeof(rx_line));
}

void uart_proto_poll(void)
{
  char ch = 0;
  size_t bytes_read = 0;
  while (sl_iostream_read(sl_iostream_vcom_handle, &ch, 1, &bytes_read) == SL_STATUS_OK && bytes_read == 1) {
    if (ch == '\r') {
      continue;
    }
    if (ch == '\n') {
      rx_line[rx_pos] = '\0';
      if (rx_pos > 0) {
        process_command_line(rx_line);
      }
      rx_pos = 0;
    } else if (rx_pos < (RX_LINE_MAX - 1U)) {
      rx_line[rx_pos++] = ch;
    } else {
      rx_pos = 0;
    }
  }
}
