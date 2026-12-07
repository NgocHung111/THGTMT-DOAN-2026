#define _DEFAULT_SOURCE
#include "proto.h"
#include "db.h"
#include "log.h"
#include "serial.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define ACK_TIMEOUT_MS 500
#define MAX_TRIES      3

unsigned bad_frames;
struct reading last_reading;
char last_cfg[64];
unsigned cfg_generation;

static char pending[96];          // command waiting for ACK, "" if none
static long long pending_at;
static int pending_tries;

long long now_ms(void)
{
#ifdef _WIN32
    return (long long)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
#endif
}

static unsigned char xor_cs(const char *s, size_t n)
{
    unsigned char c = 0;
    while (n--) c ^= (unsigned char)*s++;
    return c;
}

void send_frame(int fd, const char *body)
{
    char buf[128];
    int n = snprintf(buf, sizeof buf, "$%s*%02X\n", body, xor_cs(body, strlen(body)));
    if (fd >= 0 && serial_write(fd, buf, n) != n)
        log_msg("write failed: %s", strerror(errno));
}

void send_cmd(int fd, const char *body)
{
    if (pending[0]) { log_msg("busy: still waiting ACK for %s", pending); return; }
    snprintf(pending, sizeof pending, "%s", body);
    pending_tries = 1;
    pending_at = now_ms();
    send_frame(fd, pending);
}

void proto_tick(int fd, long long now)
{
    if (!pending[0] || now - pending_at <= ACK_TIMEOUT_MS) return;
    if (pending_tries < MAX_TRIES) {
        pending_tries++;
        pending_at = now;
        log_msg("no ACK, retry %d: %s", pending_tries, pending);
        send_frame(fd, pending);
    } else {
        log_msg("FAILED: no ACK for %s", pending);
        pending[0] = 0;
    }
}

static double check(double v, double lo, double hi)
{
    return (v >= lo && v <= hi) ? v : NAN;   // NaN is stored as NULL = missing/invalid reading
}

static void handle_data(const char *s)
{
    struct reading r;                        // glibc scanf accepts "nan" for a missing sensor
    if (sscanf(s, "%d,%u,%lf,%lf,%lf,%lf,%u", &r.dev, &r.seq, &r.t1, &r.h1, &r.t2, &r.h2, &r.period) != 7) {
        bad_frames++;
        log_msg("bad DATA fields: %s", s);
        return;
    }
    r.t1 = check(r.t1, -40, 125); r.h1 = check(r.h1, 0, 100);
    r.t2 = check(r.t2, -40, 125); r.h2 = check(r.h2, 0, 100);
    last_reading = r;
    log_msg("dev %d #%u  T1 %.2f H1 %.2f  T2 %.2f H2 %.2f  period %u ms",
            r.dev, r.seq, r.t1, r.h1, r.t2, r.h2, r.period);
    if (db_insert(r.dev, r.seq, r.t1, r.h1, r.t2, r.h2) == 0)
        log_msg("  duplicate seq %u ignored", r.seq);
}

int parse_line(int fd, char *line)
{
    char *star = strrchr(line, '*');
    unsigned cs;
    if (line[0] != '$' || !star || strlen(star + 1) != 2 || sscanf(star + 1, "%2x", &cs) != 1 ||
        cs != xor_cs(line + 1, star - line - 1)) {
        bad_frames++;
        log_msg("bad frame dropped: %.90s", line);
        return 0;
    }
    *star = 0;
    char *body = line + 1;

    if (!strncmp(body, "DATA,", 5)) {
        handle_data(body + 5);
    } else if (!strcmp(body, "HB")) {
        // heartbeat: caller updates its alive timer
    } else if (!strncmp(body, "ACK,", 4)) {
        log_msg("board: %s (%s)", body, pending);
        pending[0] = 0;
    } else if (!strcmp(body, "NAK,CRC") && pending[0] && pending_tries < MAX_TRIES) {
        pending_tries++;                     // board got a corrupted frame: resend
        pending_at = now_ms();
        send_frame(fd, pending);
    } else if (!strncmp(body, "NAK,", 4)) {
        log_msg("board rejected %s: %s", pending, body);
        pending[0] = 0;
    } else {
        if (!strncmp(body, "CFG,", 4)) {
            snprintf(last_cfg, sizeof last_cfg, "%s", body + 4);
            cfg_generation++;
        }
        log_msg("board: %.100s", body);
    }
    return 1;
}
