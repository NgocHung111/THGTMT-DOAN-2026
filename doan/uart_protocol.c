#include "uart_protocol.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sl_iostream.h"
#include "sl_iostream_init_usart_instances.h"

#define UART_PROTOCOL_RX_CHUNK_SIZE 32U
#define UART_PROTOCOL_LINE_SIZE    96U

static char rx_line[UART_PROTOCOL_LINE_SIZE];
static size_t rx_line_length;
static bool rx_line_active;
static bool rx_line_overflow;

static uint8_t calculate_checksum(const char *data, size_t length)
{
  uint8_t checksum = 0U;
  size_t index;

  for (index = 0U; index < length; index++) {
    checksum ^= (uint8_t)data[index];
  }

  return checksum;
}

static bool parse_hex_byte(const char *text, uint8_t *value)
{
  uint8_t result = 0U;
  uint8_t index;

  for (index = 0U; index < 2U; index++) {
    char digit = text[index];

    if ((digit >= '0') && (digit <= '9')) {
      result = (uint8_t)((result << 4) | (uint8_t)(digit - '0'));
    } else if ((digit >= 'A') && (digit <= 'F')) {
      result = (uint8_t)((result << 4) | (uint8_t)(digit - 'A' + 10));
    } else if ((digit >= 'a') && (digit <= 'f')) {
      result = (uint8_t)((result << 4) | (uint8_t)(digit - 'a' + 10));
    } else {
      return false;
    }
  }

  *value = result;
  return true;
}

sl_status_t uart_protocol_send_frame(const char *body)
{
  char frame[UART_PROTOCOL_LINE_SIZE + 8U];
  size_t body_length;
  int frame_length;

  if ((body == NULL) || (sl_iostream_vcom_handle == NULL)) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  body_length = strlen(body);
  if (body_length > UART_PROTOCOL_LINE_SIZE) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  frame_length = snprintf(frame,
                          sizeof(frame),
                          "$%s*%02X\n",
                          body,
                          (unsigned int)calculate_checksum(body, body_length));
  if ((frame_length < 0) || ((size_t)frame_length >= sizeof(frame))) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  return sl_iostream_write(sl_iostream_vcom_handle,
                           frame,
                           (size_t)frame_length);
}

static sl_status_t process_line(uart_protocol_command_handler_t handler)
{
  char *checksum_text;
  uint8_t received_checksum;
  size_t body_length;

  if (rx_line_overflow) {
    return uart_protocol_send_frame("NAK,LEN");
  }

  if ((rx_line_length < 5U) || (rx_line[0] != '$')) {
    return uart_protocol_send_frame("NAK,CRC");
  }

  checksum_text = strrchr(rx_line, '*');
  if ((checksum_text == NULL)
      || (strlen(checksum_text + 1U) != 2U)
      || !parse_hex_byte(checksum_text + 1U, &received_checksum)) {
    return uart_protocol_send_frame("NAK,CRC");
  }

  body_length = (size_t)(checksum_text - (rx_line + 1));
  if (calculate_checksum(rx_line + 1, body_length) != received_checksum) {
    return uart_protocol_send_frame("NAK,CRC");
  }

  *checksum_text = '\0';
  return handler(rx_line + 1);
}

void uart_protocol_init(void)
{
  rx_line_length = 0U;
  rx_line_active = false;
  rx_line_overflow = false;
}

sl_status_t uart_protocol_process_action(
  uart_protocol_command_handler_t command_handler)
{
  uint8_t rx_chunk[UART_PROTOCOL_RX_CHUNK_SIZE];
  size_t bytes_read = 0U;
  size_t index;
  sl_status_t status;
  sl_status_t processing_status = SL_STATUS_OK;

  if (command_handler == NULL) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  status = sl_iostream_read(sl_iostream_vcom_handle,
                            rx_chunk,
                            sizeof(rx_chunk),
                            &bytes_read);
  if (status == SL_STATUS_EMPTY) {
    return SL_STATUS_OK;
  }
  if (status != SL_STATUS_OK) {
    return status;
  }

  for (index = 0U; index < bytes_read; index++) {
    char value = (char)rx_chunk[index];

    if (value == '$') {
      rx_line_length = 0U;
      rx_line_active = true;
      rx_line_overflow = false;
      rx_line[rx_line_length++] = value;
      continue;
    }

    if (!rx_line_active || (value == '\r')) {
      continue;
    }

    if (value == '\n') {
      status = process_line(command_handler);
      rx_line_length = 0U;
      rx_line_active = false;
      rx_line_overflow = false;
      if ((status != SL_STATUS_OK)
          && (processing_status == SL_STATUS_OK)) {
        processing_status = status;
      }
      continue;
    }

    if (rx_line_length < (sizeof(rx_line) - 1U)) {
      rx_line[rx_line_length++] = value;
      rx_line[rx_line_length] = '\0';
    } else {
      rx_line_overflow = true;
    }
  }

  return processing_status;
}
