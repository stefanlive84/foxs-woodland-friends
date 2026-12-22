/* Host harness: runs the plugin against a scripted key list and dumps PPM screenshots.
 *   sim SCRIPT.txt OUTDIR SAVEDIR_ROOT
 * Script lines:  K tick KEY   (UP DOWN LEFT RIGHT OK BACK MENU)   |  S tick NAME   |  H tick KEYS (held mask)
 * The save path is redirected to SAVEDIR_ROOT via a chroot-ish prefix. */
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include <strings.h>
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
static long fake_now = 1766397600; /* 2025-12-22 10:00:00 UTC */

struct ev { long t; int type; char name[32]; int key; };
static struct ev evs[512];
static int nev, ei;
static int held;

/* ---- BDF font ---- */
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
static int h_size(const unsigned char *s, int *w, int *h)
{
    int x = 0; for (; *s; s++) x += gl[*s].dw; *w = x; *h = fh; return 0;
}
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
        {"RIGHT", BUTTON_RIGHT}, {"OK", BUTTON_SELECT}, {"BACK", BUTTON_VOL_DOWN}, {"MENU", BUTTON_VOL_UP}, {"HOLD", BUTTON_SELECT | BUTTON_REPEAT}, {"NONE", 0} };
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(n, k[i].n)) return k[i].c;
    return 0;
}
static long h_get(int tmo)
{
    if (tmo < 1) tmo = 1;
    tick += tmo;
    held = 0;
    for (int i = 0; i < nev; i++)
        if (evs[i].type == 'H' && tick >= evs[i].t) held = evs[i].key;
    while (ei < nev && evs[ei].type == 'H' && tick >= evs[ei].t) ei++;
    if (ei < nev && evs[ei].type == 'K' && tick >= evs[ei].t) { if (getenv("WG_TRACE")) fprintf(stderr, "key %d at %ld\n", evs[ei].key, tick); return evs[ei++].key; }
    return 0;
}
static int h_status(void) { return held; }
static void h_clear(void) {}
static long h_dflt(long e, void (*cb)(void *), void *p) { (void)e; if (cb) cb(p); return 0; }
static unsigned h_sleep(unsigned t) { tick += t; h_update(); return 0; }
static struct tm tmv;
static struct tm *h_time(void) { time_t t = fake_now + (tick - 1000) / HZ; gmtime_r(&t, &tmv); return &tmv; }
static time_t h_mktime(struct tm *t) { return timegm(t); }
static void path(const char *p, char *o) { snprintf(o, 512, "%s%s", root, p); }
static int h_mkdir(const char *p) { char o[512]; path(p, o); return mkdir(o, 0777); }
static int h_open(const char *p, int fl, ...) { char o[512]; path(p, o); return open(o, fl, 0666); }
static size_t h_strlcpy(char *d, const char *s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l >= n ? n - 1 : l; memcpy(d, s, c); d[c] = 0; } return l; }
static size_t h_strlcat(char *d, const char *s, size_t n) { size_t l = strlen(d); return l + h_strlcpy(d + l, s, n > l ? n - l : 0); }
static int h_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }

/* ---- fake music: directories read from the host, a toy audio engine ---- */
static char pl[64][260];
static int npl, pl_idx, au_state;      /* au_state: 0 stopped, 1 playing, 2 paused */
static long au_start;
static struct mp3entry cur;
static struct user_settings gset;
static struct system_status gstat = { -30 };
static int ext_ok(const char *n) { const char *d = strrchr(n, '.'); return d && (!strcasecmp(d, ".mp3") || !strcasecmp(d, ".ogg") || !strcasecmp(d, ".flac")); }
static int cmpstr(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static void add_dir(const char *dir, bool rec)
{
    char hp[512], t[64][260]; int nt = 0; path(dir, hp);
    DIR *d = opendir(hp); struct dirent *e; if (!d) return;
    while ((e = readdir(d)) && nt < 64) {
        if (e->d_name[0] == '.') continue;
        snprintf(t[nt], 260, "%s/%s", dir, e->d_name); nt++;
    }
    closedir(d);
    qsort(t, nt, 260, cmpstr);
    for (int i = 0; i < nt; i++) {
        char p2[512]; struct stat st; path(t[i], p2); stat(p2, &st);
        if (S_ISDIR(st.st_mode)) { if (rec) add_dir(t[i], rec); }
        else if (ext_ok(t[i]) && npl < 64) strcpy(pl[npl++], t[i]);
    }
}
static DIR *h_opendir(const char *p) { char o[512]; path(p, o); return opendir(o); }
static struct dirinfo h_dinfo(DIR *d, struct dirent *e) { (void)d; struct dirinfo i = { e->d_type == DT_DIR ? ATTR_DIRECTORY : 0 }; return i; }
static int h_vmin(int s) { (void)s; return -74; }
static int h_vmax(int s) { (void)s; return 6; }
static void h_sset(int s, int v) { (void)s; (void)v; }
static int h_astat(void) { return au_state == 0 ? 0 : au_state == 1 ? 1 : 3; }
static void h_astop(void) { au_state = 0; }
static void h_apause(void) { au_state = 2; }
static void h_aresume(void) { au_state = 1; }
static void h_anext(void) { if (npl) pl_idx = (pl_idx + 1) % npl; au_start = tick; }
static void h_aprev(void) { if (npl) pl_idx = (pl_idx + npl - 1) % npl; au_start = tick; }
static struct mp3entry *h_acur(void)
{
    if (!au_state || !npl) return NULL;
    strcpy(cur.path, pl[pl_idx]); cur.title = NULL; cur.artist = (pl_idx & 1) ? "The Mossy Owls" : NULL;
    cur.length = 215000; cur.elapsed = (tick - au_start) * 10 % 215000; return &cur;
}
static struct playlist_info plinfo;
static struct playlist_info *h_plcur(void) { return &plinfo; }
static int h_pltrack(struct playlist_info *p, int i, struct playlist_track_info *t) { (void)p; if (i >= npl) return -1; strcpy(t->filename, pl[i]); return 0; }
static int h_plamount(void) { return npl; }
static int h_plclear(struct playlist_info *p) { (void)p; npl = 0; return 0; }
static int h_plcreate(const char *a, const char *b) { (void)a; (void)b; return 0; }
static int h_ctxc(struct playlist_info *p, struct playlist_insert_context *c, int pos, bool q, bool pr) { (void)p; (void)c; (void)pos; (void)q; (void)pr; return 0; }
static void h_ctxr(struct playlist_insert_context *c) { (void)c; }
static int h_plins(struct playlist_info *p, const char *d, int pos, bool q, bool rec, struct playlist_insert_context *c) { (void)p; (void)pos; (void)q; (void)c; add_dir(d, rec); return 0; }
static int h_plshuf(int seed, int start) { (void)seed; (void)start; return start < 0 ? 0 : start; }
static void h_plstart(int i, unsigned long a, unsigned long b) { (void)a; (void)b; pl_idx = i; au_state = 1; au_start = tick; }

static bool h_fexists(const char *p) { char o[512]; path(p, o); return access(o, F_OK) == 0; }
static int h_remove(const char *p) { char o[512]; path(p, o); return unlink(o); }
/* a fake arcade game: earns 12 coins */
int plugin_load(const char *p, const void *param)
{
    (void)param;
    fprintf(stderr, "plugin_load %s\n", p);
    int fd = h_open("/.rockbox/woodland/result.txt", O_WRONLY | O_CREAT | O_TRUNC);
    if (fd >= 0) { const char *r = getenv("WG_RESULT") ? getenv("WG_RESULT") : "coins=12\nhappy=10\n"; write(fd, r, strlen(r)); close(fd); }
    return 0;
}

static void h_rpt(void) {}
static int h_batt(void) { return getenv("WG_BATT") ? atoi(getenv("WG_BATT")) : 80; }
static bool h_chg(void) { return getenv("WG_CHG") != NULL; }
static const struct plugin_api api = {
    h_update, h_setvp, h_font, h_mode, h_size, h_fg, h_puts, scrs, h_get, h_status, h_clear, h_dflt, h_sleep,
    &tick, h_time, h_mktime, h_mkdir, h_open, (int (*)(int))close, (ssize_t (*)(int, void *, size_t))read,
    (ssize_t (*)(int, const void *, size_t))write, memset, memmove, h_strlcpy, h_strlcat, strchr, strrchr, strcmp, strcasecmp,
    strlen, h_snprintf, srand, rand, qsort, h_opendir, closedir, readdir, h_dinfo, &gset, &gstat, h_vmin, h_vmax, h_sset,
    h_astat, h_astop, h_apause, h_aresume, h_anext, h_aprev, h_acur, h_plcur, h_pltrack, h_plamount, h_plclear,
    h_plcreate, h_ctxc, h_ctxr, h_plins, h_plshuf, h_plstart, h_fexists, h_remove, atoi, strncmp, memcpy, h_rpt, h_batt, h_chg };
const struct plugin_api *rb = &api;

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
        else if (a[0] == 'H') { e->key = 0; if (strchr(b, 'L')) e->key |= BUTTON_LEFT; if (strchr(b, 'R')) e->key |= BUTTON_RIGHT; }
        nev++;
    }
    plugin_start(NULL);
    h_update();
    return 0;
}
