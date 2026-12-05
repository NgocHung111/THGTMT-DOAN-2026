#ifndef PROTO_H
#define PROTO_H

// Frames: $BODY*CS\n, CS = XOR of BODY bytes as 2 hex digits.
//   board -> PC: $DATA,dev,seq,t1,h1,t2,h2,period_ms   $HB   $ACK,...   $NAK,...   $CFG,...
//   PC -> board: $SET,KEY,value   $GET

struct reading {
    int dev;
    unsigned seq, period;          // seq 0 = nothing received yet
    double t1, h1, t2, h2;         // NaN = missing/invalid
};

extern unsigned bad_frames;        // frames dropped this session
extern struct reading last_reading;
extern char last_cfg[64];          // body of the last $CFG reply
extern unsigned cfg_generation;    // incremented for every valid $CFG reply

long long now_ms(void);

void send_frame(int fd, const char *body);           // fire and forget
void send_cmd(int fd, const char *body);             // waits for ACK, retried by proto_tick
void proto_tick(int fd, long long now);              // ACK timeout / retry
int  parse_line(int fd, char *line);                 // 1 = valid frame (counts as alive), 0 = dropped

#endif
