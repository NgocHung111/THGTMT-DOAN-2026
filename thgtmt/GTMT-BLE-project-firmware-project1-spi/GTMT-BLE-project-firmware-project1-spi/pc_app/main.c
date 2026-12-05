// Console PC app: UART <-> EFR32. Checksummed frames, ACK/retry, heartbeat reconnect, SQLite log + stats.
// Build: make      Run: ./pcapp /dev/ttyACM0 [data.db]      (GUI version: ./pcapp_gui)
#define _DEFAULT_SOURCE
#include "db.h"
#include "link.h"
#include "proto.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <poll.h>
#endif

// 1 = a line can be read from the keyboard, 0 = waited 50 ms and nothing came, -1 = error
static int wait_keyboard(void)
{
#ifdef _WIN32
    if (_kbhit()) return 1;   // shortcut: once a key is pressed, fgets blocks the link until Enter
    Sleep(50);
    return 0;
#else
    struct pollfd pf = {0, POLLIN, 0};
    return poll(&pf, 1, 50);
#endif
}

static void help(void)
{
    puts("commands:\n"
         "  set <KEY> <value>    e.g. set PERIOD 2000, set ADVINT 100, set FILTER 1\n"
         "  get                  ask board for its config\n"
         "  stats <min> [dev]    min/max/avg over the last <min> minutes\n"
         "  quit");
}

static void print_stats(unsigned minutes, int dev)
{
    static const char *name[] = {"T1", "H1", "T2", "H2"};
    struct stats s;
    if (db_stats(minutes, dev, &s)) return;
    printf("last %u min, dev %s: %d rows, %u bad frames this session\n",
           minutes, dev < 0 ? "all" : "filtered", s.rows, bad_frames);
    for (int i = 0; i < 4; i++)
        printf("  %s  min %.2f  max %.2f  avg %.2f\n", name[i], s.min[i], s.max[i], s.avg[i]);
}

// returns 1 to quit
static int handle_input(char *in)
{
    char key[16];
    long val;
    unsigned minutes;
    int dev = -1;
    in[strcspn(in, "\r\n")] = 0;
    if (!strcmp(in, "quit")) return 1;
    if (sscanf(in, "set %15[A-Za-z] %ld", key, &val) == 2) {
        char body[64];
        for (char *k = key; *k; k++) *k = toupper((unsigned char)*k);
        snprintf(body, sizeof body, "SET,%s,%ld", key, val);
        send_cmd(link_fd(), body);
    } else if (!strcmp(in, "get")) {
        send_frame(link_fd(), "GET");
    } else if (sscanf(in, "stats %u %d", &minutes, &dev) >= 1) {
        print_stats(minutes, dev);
    } else if (in[0]) {
        help();
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <serial port> [db file]\n", argv[0]);
        return 1;
    }
    if (db_open(argc > 2 ? argv[2] : "data.db")) return 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    help();
    link_init(argv[1]);

    for (;;) {
        int r = wait_keyboard();
        if (r < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }
        if (r > 0) {
            char in[96];
            if (!fgets(in, sizeof in, stdin) || handle_input(in)) break;
        }
        link_poll();
    }

    db_close();
    return 0;
}
