#define _DEFAULT_SOURCE
#include "link.h"
#include "log.h"
#include "proto.h"
#include "serial.h"

#include <errno.h>
#include <string.h>

#define HB_TIMEOUT_MS 3000

static const char *port;
static int fd = -1;
static long long next_open, last_rx;
static int last_err;
static char rx[256];
static size_t rn;

void link_init(const char *p) { port = p; }
int  link_fd(void)            { return fd; }

static void drop(const char *why, long long t)
{
    log_msg("%s, reconnecting...", why);
    serial_close(fd);
    fd = -1;
    next_open = t + 1000;
}

void link_poll(void)
{
    long long t = now_ms();

    if (fd < 0 && t >= next_open) {
        fd = serial_open(port);
        if (fd >= 0) {
            log_msg("connected to %s", port);
            last_rx = t;
            rn = 0;
            last_err = 0;
            send_frame(fd, "GET");            // resync config after (re)connect
        } else {
            int err = errno;
            if (err != last_err)              // print once per new error, not every retry
                log_msg("cannot open %s: %s (retrying every 1 s)", port, strerror(err));
            last_err = err;
            next_open = t + 1000;
        }
    }
    if (fd >= 0 && t - last_rx > HB_TIMEOUT_MS) drop("heartbeat lost", t);
    proto_tick(fd, t);

    while (fd >= 0) {
        char b[256];
        int n = serial_read(fd, b, sizeof b);
        if (n == 0) break;                                         // no more data for now
        if (n < 0) { drop("port lost", t); break; }                // e.g. USB unplugged
        for (int i = 0; i < n; i++) {
            char c = b[i];
            if (c == '\n') {
                rx[rn] = 0;
                if (rn && parse_line(fd, rx)) last_rx = now_ms();
                rn = 0;
            } else if (c != '\r') {
                if (rn < sizeof rx - 1) rx[rn++] = c;
                else rn = 0;              // overlong line: drop it, the rest fails the checksum
            }
        }
    }
}
