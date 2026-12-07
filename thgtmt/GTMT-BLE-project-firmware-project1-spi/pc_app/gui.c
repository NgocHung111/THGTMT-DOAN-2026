// GUI PC app (raylib + raygui): live values, board config, graphs and stats read back from SQLite, log.
// Build: make      Run: ./pcapp_gui /dev/ttyACM0 [data.db]
#include "db.h"
#include "link.h"
#include "log.h"
#include "proto.h"

#include "raylib.h"
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define MAX_POINTS 2000

static const char *NAME[] = {"T1", "H1", "T2", "H2"};
static Font ui_font;                             // font.ttf next to the exe; raylib falls back to its default font

static void text(const char *t, float x, float y, int size, Color c)
{
    DrawTextEx(ui_font, t, (Vector2){x, y}, size, 1, c);
}
static struct point pts[MAX_POINTS];

static void sync_config_from_board(const char *cfg, unsigned generation,
                                   unsigned *seen_generation, int *period,
                                   int *advint, int *filter)
{
    unsigned board_period, board_filter, board_advint;

    if (!cfg[0] || generation == *seen_generation) return;
    if (sscanf(cfg, "%*u,%u,%u,%u,%*d", &board_period,
               &board_filter, &board_advint) != 3) return;

    if (board_period >= 2000 && board_period <= 3600000)
        *period = (int)board_period;
    if (board_advint >= 20 && board_advint <= 10000)
        *advint = (int)board_advint;
    if (board_filter <= 2)
        *filter = (int)board_filter;

    *seen_generation = generation;
}

static const char *fmtv(double v)               // NaN -> "--"
{
    static char buf[8][16];
    static int i;
    i = (i + 1) % 8;
    if (isnan(v)) return "--";
    snprintf(buf[i], sizeof buf[i], "%.2f", v);
    return buf[i];
}

// Plot columns a and b of pts[0..n) over the last `minutes`.
static void draw_graph(Rectangle r, const char *title, int a, int b, int n, unsigned minutes)
{
    const int c[2] = {a, b};
    const Color color[2] = {RED, BLUE};
    Rectangle p = {r.x + 50, r.y + 15, r.width - 65, r.height - 35};

    GuiGroupBox(r, title);
    DrawRectangleLinesEx(p, 1, LIGHTGRAY);
    text(TextFormat("-%u min", minutes), p.x, p.y + p.height + 4, 12, GRAY);
    text("now", p.x + p.width - 22, p.y + p.height + 4, 12, GRAY);
    for (int k = 0; k < 2; k++) text(NAME[c[k]], p.x + p.width - 60 + 30 * k, p.y + 4, 14, color[k]);

    double lo = INFINITY, hi = -INFINITY;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 2; k++)
            if (!isnan(pts[i].v[c[k]])) { lo = fmin(lo, pts[i].v[c[k]]); hi = fmax(hi, pts[i].v[c[k]]); }
    if (lo > hi) {
        text("no data", p.x + p.width / 2 - 25, p.y + p.height / 2 - 7, 14, GRAY);
        return;
    }
    if (hi - lo < 1) { double m = (hi + lo) / 2; lo = m - 0.5; hi = m + 0.5; }

    for (int g = 0; g <= 4; g++) {                // y grid + labels
        float y = p.y + p.height * g / 4;
        DrawLine(p.x, y, p.x + p.width, y, Fade(LIGHTGRAY, 0.6f));
        text(TextFormat("%.1f", hi - (hi - lo) * g / 4), r.x + 6, y - 6, 12, GRAY);
    }

    double now = (double)time(NULL), span = minutes * 60.0;
    for (int k = 0; k < 2; k++) {
        Vector2 prev = {0};
        int have = 0;
        for (int i = 0; i < n; i++) {
            double v = pts[i].v[c[k]];
            if (isnan(v)) { have = 0; continue; }  // gap where the sensor was missing
            Vector2 q = {p.x + p.width * (float)(1 - (now - pts[i].ts) / span),
                         p.y + p.height * (float)((hi - v) / (hi - lo))};
            if (have) DrawLineEx(prev, q, 2, color[k]);
            else DrawCircleV(q, 2, color[k]);
            prev = q;
            have = 1;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <serial port> [db file]\n", argv[0]);
        return 1;
    }
    if (db_open(argc > 2 ? argv[2] : "data.db")) return 1;
    link_init(argv[1]);

    InitWindow(1000, 720, "EFR32 temperature / humidity monitor");
    SetTargetFPS(30);
    GuiSetStyle(DEFAULT, TEXT_SIZE, 16);
    ui_font = LoadFontEx("font.ttf", 32, NULL, 0);   // load big, draw smaller: stays sharp
    SetTextureFilter(ui_font.texture, TEXTURE_FILTER_BILINEAR);
    GuiSetFont(ui_font);

    int period = 2000, advint = 100, filter = 0, minutes = 10, dev = 1;
    bool ed_period = false, ed_adv = false, ed_min = false, ed_dev = false;
    unsigned seen_cfg_generation = 0;
    struct stats st = {0};
    int n = 0;
    double next_query = 0;

    while (!WindowShouldClose()) {
        link_poll();
        sync_config_from_board(last_cfg, cfg_generation, &seen_cfg_generation,
                               &period, &advint, &filter);
        int fd = link_fd();

        if (GetTime() >= next_query) {           // graph + stats come from the database, refresh 1/s
            n = db_history(minutes, dev, pts, MAX_POINTS);   // one device: a line must not mix boards
            db_stats(minutes, dev, &st);
            next_query = GetTime() + 1;
        }

        BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));

        // status bar
        DrawRectangle(0, 0, 1000, 32, Fade(LIGHTGRAY, 0.5f));
        text(fd >= 0 ? "CONNECTED" : "DISCONNECTED", 10, 8, 18, fd >= 0 ? DARKGREEN : RED);
        text(TextFormat("%s   bad frames: %u   board cfg: %s", argv[1], bad_frames,
                            last_cfg[0] ? last_cfg : "?"), 170, 9, 16, DARKGRAY);

        // live values
        struct reading *r = &last_reading;
        GuiGroupBox((Rectangle){10, 45, 300, 210}, "Live data");
        if (r->seq) {
            text(TextFormat("dev %d   seq %u   period %u ms", r->dev, r->seq, r->period), 22, 60, 16, DARKGRAY);
            const double v[4] = {r->t1, r->h1, r->t2, r->h2};
            for (int i = 0; i < 4; i++)
                text(TextFormat("%s  %s %s", NAME[i], fmtv(v[i]), i % 2 ? "%" : "C"),
                         22, 90 + 40 * i, 28, i % 2 ? BLUE : RED);
        } else {
            text("waiting for data...", 22, 60, 16, GRAY);
        }

        // configuration
        GuiGroupBox((Rectangle){10, 270, 300, 305}, "Board configuration");
        if (fd < 0) GuiDisable();
        if (GuiValueBox((Rectangle){120, 285, 100, 30}, "PERIOD ms ", &period, 2000, 3600000, ed_period)) ed_period = !ed_period;
        if (GuiButton((Rectangle){230, 285, 70, 30}, "Send")) send_cmd(fd, TextFormat("SET,PERIOD,%d", period));
        if (GuiValueBox((Rectangle){120, 325, 100, 30}, "ADVINT ms ", &advint, 20, 10000, ed_adv)) ed_adv = !ed_adv;
        if (GuiButton((Rectangle){230, 325, 70, 30}, "Send")) send_cmd(fd, TextFormat("SET,ADVINT,%d", advint));
        GuiLabel((Rectangle){20, 365, 100, 30}, "FILTER");
        GuiToggleGroup((Rectangle){20, 395, 90, 30}, "None;Avg;Median", &filter);
        if (GuiButton((Rectangle){230, 435, 70, 30}, "Send")) send_cmd(fd, TextFormat("SET,FILTER,%d", filter));
        if (GuiButton((Rectangle){20, 480, 280, 34}, "Read config from board (GET)")) send_frame(fd, "GET");
        GuiEnable();
        text("Board answers ACK / NAK - see log below", 20, 530, 14, GRAY);

        // query controls
        GuiGroupBox((Rectangle){320, 45, 670, 45}, "Database query");
        if (GuiSpinner((Rectangle){420, 55, 120, 26}, "Last min ", &minutes, 1, 10080, ed_min)) ed_min = !ed_min;
        if (GuiSpinner((Rectangle){700, 55, 120, 26}, "Device ", &dev, 1, 255, ed_dev)) ed_dev = !ed_dev;
        text(TextFormat("%d rows", st.rows), 850, 60, 16, DARKGRAY);

        draw_graph((Rectangle){320, 100, 670, 195}, "Temperature (C)", 0, 2, n, minutes);
        draw_graph((Rectangle){320, 305, 670, 195}, "Humidity (%)", 1, 3, n, minutes);

        // stats
        GuiGroupBox((Rectangle){320, 510, 670, 65}, "Statistics (min / max / avg)");
        for (int i = 0; i < 4; i++)
            text(TextFormat("%s  %s / %s / %s", NAME[i], fmtv(st.min[i]), fmtv(st.max[i]), fmtv(st.avg[i])),
                     330 + 330 * (i % 2), 522 + 24 * (i / 2), 16, i % 2 ? BLUE : RED);

        // log
        GuiGroupBox((Rectangle){10, 590, 980, 120}, "Log");
        for (int i = 0; i < LOG_LINES; i++) text(log_line(i), 20, 600 + 18 * i, 14, DARKGRAY);

        EndDrawing();
    }

    UnloadFont(ui_font);
    CloseWindow();
    db_close();
    return 0;
}
