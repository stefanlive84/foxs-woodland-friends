/* Host harness: runs one arcade plugin against a key script and dumps PPM screenshots.
 *   sim SCRIPT.txt OUTDIR ROOTDIR      (ROOTDIR stands in for the device's "/")
 * Script lines: K tick KEY | R tick KEY (auto-repeat press) | S tick NAME   KEY = UP DOWN LEFT RIGHT OK */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include "plugin.h"

static fb_data fb[LCD_WIDTH * LCD_HEIGHT];
static struct frame_buffer_t fbuf = { fb, LCD_WIDTH };
static struct viewport vp = { &fbuf };
static struct viewport *vpp = &vp;
static struct screen scr = { &vpp };
static struct screen *scrs[1] = { &scr };
static volatile long tick = 1000;
static unsigned fgc;
static const char *root, *outdir;
struct ev { long t; int type; char name[32]; int key; };
static struct ev evs[1024];
static int nev, ei;

struct glyph { int dw, w, h, xo, yo; uint8_t rows[16][4]; };
static struct glyph gl[256];
static int ascent = 8, fh = 8;
static void load_font(const char *path)
{
    FILE *f = fopen(path, "r"); char ln[256]; int enc = -1; struct glyph *g = NULL; int row = -1;
    if (!f) { fprintf(stderr, "no font\n"); exit(2); }
    while (fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, "FONT_ASCENT", 11)) ascent = atoi(ln + 11);
        else if (!strncmp(ln, "ENCODING", 8)) { enc = atoi(ln + 8); g = enc >= 0 && enc < 256 ? &gl[enc] : NULL; }
        else if (g && !strncmp(ln, "DWIDTH", 6)) g->dw = atoi(ln + 6);
        else if (g && !strncmp(ln, "BBX", 3)) sscanf(ln + 3, "%d %d %d %d", &g->w, &g->h, &g->xo, &g->yo);
        else if (g && !strncmp(ln, "BITMAP", 6)) row = 0;
        else if (g && !strncmp(ln, "ENDCHAR", 7)) { row = -1; g = NULL; }
        else if (g && row >= 0 && row < 16) { for (int i = 0; i < 4 && ln[2 * i] && ln[2 * i] != '\n'; i++) { char b[3] = { ln[2 * i], ln[2 * i + 1], 0 }; g->rows[row][i] = strtol(b, NULL, 16); } row++; }
    }
    fclose(f);
}

static void h_update(void)
{
    while (ei < nev && evs[ei].type == 'S' && tick >= evs[ei].t) {
        char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, evs[ei].name);
        FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH, LCD_HEIGHT);
        for (int i = 0; i < LCD_WIDTH * LCD_HEIGHT; i++) { uint16_t v = fb[i]; fputc((v >> 11) << 3 | (v >> 13), f); fputc(((v >> 5) & 63) << 2 | ((v >> 9) & 3), f); fputc((v & 31) << 3 | ((v >> 2) & 7), f); }
        fclose(f); ei++;
    }
}
static struct viewport *h_setvp(struct viewport *v) { (void)v; return &vp; }
static void h_font(int f) { (void)f; }
static void h_mode(int m) { (void)m; }
static int h_size(const unsigned char *s, int *w, int *h) { int x = 0; for (; *s; s++) x += gl[*s].dw; *w = x; *h = fh; return 0; }
static void h_fg(unsigned c) { fgc = c; }
static void h_puts(int x, int y, const unsigned char *s)
{
    for (; *s; s++) {
        struct glyph *g = &gl[*s];
        for (int r = 0; r < g->h; r++)
            for (int c = 0; c < g->w; c++)
                if (g->rows[r][c / 8] & (0x80 >> (c % 8))) {
                    int px = x + g->xo + c, py = y + ascent - g->yo - g->h + r;
                    if (px >= 0 && px < LCD_WIDTH && py >= 0 && py < LCD_HEIGHT) fb[py * LCD_WIDTH + px] = fgc;
                }
        x += g->dw;
    }
}
static long h_get(int tmo)
{
    if (tmo < 1) tmo = 1;
    tick += tmo;
    h_update();
    if (ei < nev && evs[ei].type != 'S' && tick >= evs[ei].t) return evs[ei++].key;
    if (ei >= nev) { fprintf(stderr, "script done\n"); exit(0); }
    return 0;
}
static void h_clear(void) {}
static long h_dflt(long e) { (void)e; return 0; }
static unsigned h_sleep(unsigned t) { tick += t; h_update(); return 0; }
static void path(const char *p, char *o) { snprintf(o, 512, "%s%s", root, p); }
static int h_mkdir(const char *p) { char o[512]; path(p, o); return mkdir(o, 0777); }
static int h_open(const char *p, int fl, ...) { char o[512]; path(p, o); return open(o, fl, 0666); }
static size_t h_strlen(const char *s) { return strlen(s); }
static int h_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static const struct plugin_api api = { h_update, h_setvp, h_font, h_mode, h_size, h_fg, h_puts, scrs, h_get, h_clear, h_dflt, h_sleep,
    &tick, h_mkdir, h_open, (int (*)(int))close, (ssize_t (*)(int, void *, size_t))read, (ssize_t (*)(int, const void *, size_t))write,
    memset, memcpy, h_strlen, h_snprintf, srand, rand };
const struct plugin_api *rb = &api;

static int keycode(const char *n)
{
    static const struct { const char *n; int c; } k[] = { {"UP", BUTTON_UP}, {"DOWN", BUTTON_DOWN}, {"LEFT", BUTTON_LEFT},
        {"RIGHT", BUTTON_RIGHT}, {"OK", BUTTON_SELECT} };
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(n, k[i].n)) return k[i].c;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    root = argv[3]; outdir = argv[2];
    load_font(getenv("WG_FONT") ? getenv("WG_FONT") : "08-Rockfont.bdf");
    FILE *f = fopen(argv[1], "r"); char ln[128];
    while (f && fgets(ln, sizeof ln, f) && nev < 1024) {
        char a[32], b[32]; long t; struct ev *e = &evs[nev];
        if (sscanf(ln, "%31s %ld %31s", a, &t, b) < 3) continue;
        e->t = 1000 + t; e->type = a[0]; strcpy(e->name, b);
        if (a[0] == 'K') e->key = keycode(b);
        else if (a[0] == 'R') e->key = keycode(b) | BUTTON_REPEAT;
        nev++;
    }
    srand(7);
    plugin_start(NULL);
    h_update();
    return 0;
}
