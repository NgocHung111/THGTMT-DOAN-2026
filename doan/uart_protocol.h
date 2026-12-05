#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include "sl_status.h"

typedef sl_status_t (*uart_protocol_command_handler_t)(char *body);

void uart_protocol_init(void);
sl_status_t uart_protocol_process_action(
  uart_protocol_command_handler_t command_handler);
sl_status_t uart_protocol_send_frame(const char *body);

#endif
