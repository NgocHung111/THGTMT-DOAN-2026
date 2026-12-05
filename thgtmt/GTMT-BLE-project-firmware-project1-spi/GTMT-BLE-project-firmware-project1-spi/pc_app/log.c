#include "log.h"

#include <stdarg.h>
#include <stdio.h>

static char lines[LOG_LINES][128];
static int head;                  // next slot to write = oldest line

void log_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(lines[head], sizeof lines[0], fmt, ap);
    va_end(ap);
    puts(lines[head]);
    head = (head + 1) % LOG_LINES;
}

const char *log_line(int i)
{
    return lines[(head + i) % LOG_LINES];
}
