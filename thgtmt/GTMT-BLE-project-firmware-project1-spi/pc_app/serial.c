#define _DEFAULT_SOURCE
#include "serial.h"

#ifdef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>

// The HANDLE is wrapped in a CRT fd so the rest of the app keeps using a plain int.
static HANDLE h(int fd) { return (HANDLE)_get_osfhandle(fd); }

int serial_open(const char *port)
{
    char path[64];
    snprintf(path, sizeof path, "\\\\.\\%s", port);           // needed for COM10 and up, fine for COM1-9
    if (port[0] == '\\') snprintf(path, sizeof path, "%s", port);
    HANDLE p = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (p == INVALID_HANDLE_VALUE) {
        errno = GetLastError() == ERROR_FILE_NOT_FOUND ? ENOENT : EACCES;
        return -1;
    }
    DCB dcb = {.DCBlength = sizeof dcb};
    COMMTIMEOUTS to = {.ReadIntervalTimeout = MAXDWORD};      // ReadFile returns at once, even with 0 bytes
    if (!GetCommState(p, &dcb)) goto fail;
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = FALSE;
    dcb.fOutX = dcb.fInX = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(p, &dcb) || !SetCommTimeouts(p, &to)) goto fail;
    PurgeComm(p, PURGE_RXCLEAR | PURGE_TXCLEAR);
    int fd = _open_osfhandle((intptr_t)p, _O_BINARY);
    if (fd < 0) goto fail;
    return fd;
fail:
    errno = EIO;
    CloseHandle(p);
    return -1;
}

int serial_read(int fd, char *buf, int n)
{
    DWORD got;
    return ReadFile(h(fd), buf, n, &got, NULL) ? (int)got : -1;   // fails when the USB cable is pulled
}

int serial_write(int fd, const char *buf, int n)
{
    DWORD put;
    return WriteFile(h(fd), buf, n, &put, NULL) ? (int)put : -1;
}

void serial_close(int fd) { _close(fd); }                    // also closes the HANDLE

#else
#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

int serial_open(const char *port)
{
    int f = open(port, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (f < 0) return -1;
    struct termios tio;
    if (tcgetattr(f, &tio)) { close(f); return -1; }
    cfmakeraw(&tio);                       // 8 data bits, no parity
    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~(CSTOPB | CRTSCTS);    // 1 stop bit, no flow control
    if (tcsetattr(f, TCSANOW, &tio)) { close(f); return -1; }
    tcflush(f, TCIOFLUSH);
    return f;
}

int serial_read(int fd, char *buf, int n)
{
    ssize_t r = read(fd, buf, n);
    if (r < 0 && (errno == EAGAIN || errno == EINTR)) return 0;   // no data for now
    return r > 0 ? (int)r : -1;                                   // 0 = EOF, e.g. USB unplugged
}

int serial_write(int fd, const char *buf, int n) { return (int)write(fd, buf, n); }

void serial_close(int fd) { close(fd); }
#endif
