#ifndef DB_H
#define DB_H

// Value columns everywhere: 0 = t1, 1 = h1, 2 = t2, 3 = h2. NaN = no data.
struct stats { int rows; double min[4], max[4], avg[4]; };
struct point { long long ts; double v[4]; };          // ts = unix seconds

int  db_open(const char *path);                       // 0 ok, -1 error
int  db_insert(int dev, unsigned seq, double t1, double h1, double t2, double h2);  // 1 new, 0 duplicate, -1 error
int  db_stats(unsigned minutes, int dev, struct stats *s);           // dev < 0 = all; 0 ok, -1 error
int  db_history(unsigned minutes, int dev, struct point *p, int max); // newest max rows, oldest first; returns count
void db_close(void);

#endif
