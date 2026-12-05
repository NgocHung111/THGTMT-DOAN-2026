#ifndef UART_PROTO_H
#define UART_PROTO_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void uart_proto_init(void);
void uart_proto_poll(void);
void uart_proto_send_data(uint32_t seq, float t1, float h1, float t2, float az2, uint32_t uptime_ms);
void uart_proto_send_heartbeat(void);

#ifdef __cplusplus
}
#endif

#endif // UART_PROTO_H
