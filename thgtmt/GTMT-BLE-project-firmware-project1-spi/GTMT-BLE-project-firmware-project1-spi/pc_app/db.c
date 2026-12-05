#include "db.h"
#include "log.h"

#include <math.h>
#include <sqlite3.h>
#include <time.h>

static sqlite3 *db;
static sqlite3_stmt *ins;

#define WINDOW " ts >= CAST(strftime('%s','now') AS INTEGER) - ?1*60 AND (?2 < 0 OR dev_id = ?2)"

int db_open(const char *path)
{
    const char *schema =
        "CREATE TABLE IF NOT EXISTS readings("
        " id INTEGER PRIMARY KEY, dev_id INTEGER NOT NULL, seq INTEGER NOT NULL, ts INTEGER NOT NULL,"
        " t1 REAL, h1 REAL, t2 REAL, h2 REAL, synced INTEGER DEFAULT 0,"
        " UNIQUE(dev_id, seq));"
        "CREATE INDEX IF NOT EXISTS readings_ts ON readings(ts);";
    if (sqlite3_open(path, &db) != SQLITE_OK ||
        sqlite3_exec(db, schema, NULL, NULL, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO readings(dev_id,seq,ts,t1,h1,t2,h2)"
                               " VALUES(?,?,?,?,?,?,?)", -1, &ins, NULL) != SQLITE_OK) {
        log_msg("db error: %s", sqlite3_errmsg(db));
        return -1;
    }
    return 0;
}

int db_insert(int dev, unsigned seq, double t1, double h1, double t2, double h2)
{
    sqlite3_bind_int(ins, 1, dev);
    sqlite3_bind_int64(ins, 2, seq);
    sqlite3_bind_int64(ins, 3, (sqlite3_int64)time(NULL));
    sqlite3_bind_double(ins, 4, t1);         // NaN binds as NULL
    sqlite3_bind_double(ins, 5, h1);
    sqlite3_bind_double(ins, 6, t2);
    sqlite3_bind_double(ins, 7, h2);
    int rc = sqlite3_step(ins);
    sqlite3_reset(ins);
    if (rc != SQLITE_DONE) {
        log_msg("db insert failed: %s", sqlite3_errmsg(db));
        return -1;
    }
    return sqlite3_changes(db) > 0;
}

static double col(sqlite3_stmt *q, int i)
{
    return sqlite3_column_type(q, i) == SQLITE_NULL ? NAN : sqlite3_column_double(q, i);
}

int db_stats(unsigned minutes, int dev, struct stats *s)
{
    sqlite3_stmt *q;
    const char *sql =
        "SELECT COUNT(*), MIN(t1),MAX(t1),AVG(t1), MIN(h1),MAX(h1),AVG(h1),"
        "       MIN(t2),MAX(t2),AVG(t2), MIN(h2),MAX(h2),AVG(h2)"
        " FROM readings WHERE" WINDOW;
    if (sqlite3_prepare_v2(db, sql, -1, &q, NULL) != SQLITE_OK) {
        log_msg("query failed: %s", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_int(q, 1, minutes);
    sqlite3_bind_int(q, 2, dev);
    int rc = sqlite3_step(q) == SQLITE_ROW ? 0 : -1;
    if (rc == 0) {
        s->rows = sqlite3_column_int(q, 0);
        for (int i = 0; i < 4; i++) {
            s->min[i] = col(q, 1 + 3 * i);
            s->max[i] = col(q, 2 + 3 * i);
            s->avg[i] = col(q, 3 + 3 * i);
        }
    }
    sqlite3_finalize(q);
    return rc;
}

int db_history(unsigned minutes, int dev, struct point *p, int max)
{
    sqlite3_stmt *q;
    const char *sql = "SELECT ts,t1,h1,t2,h2 FROM readings WHERE" WINDOW " ORDER BY ts DESC, id DESC LIMIT ?3";
    if (sqlite3_prepare_v2(db, sql, -1, &q, NULL) != SQLITE_OK) {
        log_msg("query failed: %s", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_int(q, 1, minutes);
    sqlite3_bind_int(q, 2, dev);
    sqlite3_bind_int(q, 3, max);
    int n = 0;
    while (n < max && sqlite3_step(q) == SQLITE_ROW) {
        p[n].ts = sqlite3_column_int64(q, 0);
        for (int i = 0; i < 4; i++) p[n].v[i] = col(q, 1 + i);
        n++;
    }
    sqlite3_finalize(q);
    for (int i = 0; i < n / 2; i++) {        // newest-first -> oldest-first
        struct point t = p[i];
        p[i] = p[n - 1 - i];
        p[n - 1 - i] = t;
    }
    return n;
}

void db_close(void)
{
    sqlite3_finalize(ins);
    sqlite3_close(db);
}
