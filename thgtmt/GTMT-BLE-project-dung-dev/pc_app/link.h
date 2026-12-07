#ifndef LINK_H
#define LINK_H

// Serial connection to the board: (re)open, heartbeat watchdog, read and parse lines.
void link_init(const char *port);
void link_poll(void);     // non-blocking, call often (every loop / frame)
int  link_fd(void);       // -1 while disconnected

#endif
