#ifndef LOG_H
#define LOG_H

#define LOG_LINES 6

void        log_msg(const char *fmt, ...);   // prints to stdout and keeps the last LOG_LINES for the GUI
const char *log_line(int i);                 // 0 = oldest, "" if empty

#endif
