#ifndef SERIAL_H
#define SERIAL_H

// 115200 8N1, raw, non-blocking. Works on Linux (/dev/ttyACM0) and Windows (COM3, \\.\COM10).
int  serial_open(const char *port);                       // fd, or -1 on error
int  serial_read(int fd, char *buf, int n);               // bytes read, 0 = nothing yet, -1 = port lost
int  serial_write(int fd, const char *buf, int n);        // bytes written, -1 = error
void serial_close(int fd);

#endif
