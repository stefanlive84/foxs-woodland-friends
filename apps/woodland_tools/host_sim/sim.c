/* Host harness for the Tools suite: runs woodland_tools_menu() against a scripted key list
 * and dumps PPM screenshots.   wt-sim SCRIPT.txt OUTDIR SAVEROOT
 * Script lines:  K tick KEY (UP DOWN LEFT RIGHT OK BACK USB) | S tick NAME
 * Env: WG_FONT=<bdf>  WG_NOW=<unix secs, fake clock start>  WT_DEMO=1 (pre-filled data)
 *      WT_PET=1 (after the menu returns, behave like the pet loop: tick every 250 ms) */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include "plugin.h"
#include "tools_int.h"

static fb_data fb[LCD_WIDTH * LCD_HEIGHT];
static struct frame_buffer_t fbuf = { fb, LCD_WIDTH };
static struct viewport vp = { &fbuf };
static struct viewport *vpp = &vp;
static struct screen scr = { &vpp };
static struct screen *scrs[1] = { &scr };
static volatile long tick = 1000;
static unsigned fgc;
static const char *root, *outdir;
static long fake_now = 1766397590; /* 2025-12-22 10:00:00 UTC minus 10 s */
static int ei_dummy;

struct ev { long t; int type; char name[32]; int key; };
static struct ev evs[512];
static int nev, ei;

struct glyph { int dw, w, h, xo, yo; uint8_t rows[16][4]; int ok; };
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
        else if (g && !strncmp(ln, "ENDCHAR", 7)) { g->ok = 1; row = -1; g = NULL; }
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
    if (ei >= nev) exit(0);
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
static int keycode(const char *n)
{
    static const struct { const char *n; int c; } k[] = { {"UP", BUTTON_UP}, {"DOWN", BUTTON_DOWN}, {"LEFT", BUTTON_LEFT},
        {"RIGHT", BUTTON_RIGHT}, {"OK", BUTTON_SELECT}, {"BACK", BUTTON_VOL_DOWN}, {"USB", (int)SYS_USB_CONNECTED}, {"NONE", 0} };
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(n, k[i].n)) return k[i].c;
    return 0;
}
static long h_get(int tmo)
{
    if (tmo < 1) tmo = 1;
    tick += tmo;
    if (ei < nev && evs[ei].type == 'K' && tick >= evs[ei].t) return evs[ei++].key;
    return 0;
}
static void h_clear(void) {}
static int usb_seen;
static long h_dflt(long e, void (*cb)(void *), void *p) { if (e == (long)SYS_USB_CONNECTED) usb_seen = 1; if (cb) cb(p); return e; }
static unsigned h_sleep(unsigned t) { tick += t; return 0; }
static struct tm tmv;
static struct tm *h_time(void) { time_t t = fake_now + (tick - 1000) / HZ; gmtime_r(&t, &tmv); return &tmv; }
static time_t h_mktime(struct tm *t) { return timegm(t); }
static void path(const char *p, char *o) { snprintf(o, 512, "%s%s", root, p); }
static int h_mkdir(const char *p) { char o[512]; path(p, o); return mkdir(o, 0777); }
static int h_open(const char *p, int fl, ...) { char o[512]; path(p, o); return open(o, fl, 0666); }
static size_t h_strlcpy(char *d, const char *s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l >= n ? n - 1 : l; memcpy(d, s, c); d[c] = 0; } return l; }
static int h_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static bool h_fexists(const char *p) { char o[512]; path(p, o); return access(o, F_OK) == 0; }
static struct user_settings gset = { 3 };
static int music_playing_flag = 1, music_paused;
static int h_astat(void) { return music_playing_flag ? AUDIO_STATUS_PLAY | (music_paused ? AUDIO_STATUS_PAUSE : 0) : 0; }
static void h_apause(void) { music_paused = 1; fprintf(stderr, "[audio paused]\n"); }
static void h_aresume(void) { music_paused = 0; fprintf(stderr, "[audio resumed]\n"); }
static void h_bl_on(void) {}
static void h_bright(int v) { fprintf(stderr, "[brightness %d at %ld]\n", v, tick); }
static void h_poff(void) {}
static void h_beep(unsigned f, unsigned d, unsigned a) { fprintf(stderr, "[beep %u Hz %u ms amp %u at %ld]\n", f, d, a, tick); }

static const struct plugin_api api = {
    .lcd_update = h_update, .lcd_set_viewport = h_setvp, .lcd_setfont = h_font, .lcd_set_drawmode = h_mode,
    .lcd_getstringsize = h_size, .lcd_set_foreground = h_fg, .lcd_putsxy = h_puts, .screens = scrs,
    .button_get_w_tmo = h_get, .button_clear_queue = h_clear, .default_event_handler_ex = h_dflt, .sleep = h_sleep,
    .current_tick = &tick, .get_time = h_time, .mktime = h_mktime, .mkdir = h_mkdir, .open = h_open,
    .close = (int (*)(int))close, .read = (ssize_t (*)(int, void *, size_t))read,
    .write = (ssize_t (*)(int, const void *, size_t))write, .memset = memset, .memmove = memmove, .memcpy = memcpy,
    .strlcpy = h_strlcpy, .strchr = strchr, .strcmp = strcmp, .strlen = strlen, .snprintf = h_snprintf,
    .file_exists = h_fexists, .global_settings = &gset, .audio_status = h_astat, .audio_pause = h_apause,
    .audio_resume = h_aresume, .backlight_on = h_bl_on, .backlight_set_brightness = h_bright,
    .reset_poweroff_timer = h_poff, .beep_play = h_beep };
const struct plugin_api *rb = &api;

/* what the pet game provides */
void pet_save(void) {}
void pet_tick_session(void) {}
uint32_t rtc_now(void)
{
    struct tm *t = rb->get_time();
    return t->tm_year + 1900 < 2025 ? 0 : (uint32_t)rb->mktime(t);
}

/* demo data: filled through the same struct the UI edits */
static void demo(void)
{
    (void)woodland_tools_keep_awake();                /* forces the load */
    wt.alarm[0] = (struct t_alarm){ 7, 30, 0x3e, 1, "Wake up", 0 };
    wt.alarm[1] = (struct t_alarm){ 10, 1, 0, 1, "Kettle", 0 };     /* rings 10 s into the run (one-off) */
    wt.alarm[2] = (struct t_alarm){ 22, 15, 0x41, 0, "Weekend", 0 };
    strcpy(wt.med[0].name, "Vitamin D"); strcpy(wt.med[0].dose, "1 tablet"); wt.med[0].nt = 1; wt.med[0].t[0] = 8 * 60; wt.med[0].on = 1;
    strcpy(wt.med[1].name, "Allergy"); strcpy(wt.med[1].dose, "5 ml"); wt.med[1].nt = 2; wt.med[1].t[0] = 7 * 60; wt.med[1].t[1] = 19 * 60; wt.med[1].on = 1;
    strcpy(wt.med[2].name, "Iron"); strcpy(wt.med[2].dose, "2 caps"); wt.med[2].nt = 3; wt.med[2].on = 0;
    uint32_t today = rtc_now() / 86400;
    for (int d = 0; d < 7; d++) {
        uint32_t day = today - 6 + d;
        wt.logday[day % 7] = day;
        wt.log[day % 7][0] = (d == 3 || d == 6) ? 0 : 1;
        wt.log[day % 7][1] = d == 6 ? 0 : d == 5 ? 1 : d == 2 ? 0 : 3;
    }
    strcpy(wt.note[0], "Shopping list\nmilk, eggs, bread, blackberries and a very long item that wraps around");
    strcpy(wt.note[1], "Call Sam about the garden fence on Saturday morning");
    strcpy(wt.note[3], "Wifi: woodland-guest");
    wt_save();
}

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    root = argv[3]; outdir = argv[2];
    load_font(getenv("WG_FONT") ? getenv("WG_FONT") : "08-Rockfont.bdf");
    if (getenv("WG_NOW")) fake_now = atol(getenv("WG_NOW"));
    FILE *f = fopen(argv[1], "r"); char ln[128];
    while (f && fgets(ln, sizeof ln, f) && nev < 512) {
        char a[32], b[32]; long t; struct ev *e = &evs[nev];
        if (sscanf(ln, "%31s %ld %31s", a, &t, b) < 3) continue;
        e->t = 1000 + t; e->type = a[0]; strcpy(e->name, b);
        if (a[0] == 'K') e->key = keycode(b);
        nev++;
    }
    if (f) fclose(f);
    gfx_init();
    if (getenv("WT_DEMO")) demo();
    int r = woodland_tools_menu();
    fprintf(stderr, "menu returned %d (usb_seen %d)\n", r, usb_seen);
    if (getenv("WT_PET"))
        for (;;) { rb->button_get_w_tmo(HZ / 4); woodland_tools_tick(); if (getenv("WT_DBG") && tick % 500 < 25) fprintf(stderr, "t=%ld rtc=%u\n", tick, rtc_now()); h_update(); }
    (void)ei_dummy;
    return 0;
}
