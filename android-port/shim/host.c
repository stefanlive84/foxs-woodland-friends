/* Fox's Woodland Friends for Android: the "player" around the game.
 * Implements the plugin API (plugin.h) with SDL2: a 128x160 RGB565 screen scaled up,
 * an on-screen D-pad + OK button (plus keyboard and the Android Back key),
 * files under the app's private storage, beeps, battery, and loading the
 * arcade games, each built as its own lib<name>.so in place of a .rock file. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <math.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <strings.h>
#include "SDL.h"
#include "plugin.h"
#include "font_data.h"

#define FONT_H 8
#define REPEAT_START 50   /* ms before a held button starts repeating (ticks x10 on device) */
#define REPEAT_EVERY 100

/* ---- screen ---- */
static fb_data fb[LCD_WIDTH * LCD_HEIGHT];
static struct frame_buffer_t fbuf = { fb, LCD_WIDTH };
static struct viewport vp = { &fbuf };
static struct viewport *vpp = &vp;
static struct screen scr = { &vpp };
static struct screen *scrs[1] = { &scr };
static volatile long tick;
static unsigned fgc;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int win_w, win_h;
static char root[512];
static bool in_game;            /* an arcade game is running (it has its own save hand-over) */

/* ---- layout of the screen and the buttons, in window pixels ---- */
static SDL_Rect lcd_rect;
static float pad_cx, pad_cy, pad_r;     /* D-pad centre and radius */
static float ok_cx, ok_cy, ok_r;        /* OK button */
static SDL_Rect back_rect;              /* small Back button */

static void layout(void)
{
    SDL_GetRendererOutputSize(ren, &win_w, &win_h);
    float w = win_w, h = win_h;
    if (h >= w) {                                   /* portrait: screen on top, buttons below */
        float s = fminf(w * 0.94f / LCD_WIDTH, h * 0.60f / LCD_HEIGHT);
        int sw = (int)(LCD_WIDTH * s), sh = (int)(LCD_HEIGHT * s);
        lcd_rect = (SDL_Rect){ (int)(w - sw) / 2, (int)(h * 0.04f), sw, sh };
        float top = lcd_rect.y + sh, room = h - top;
        float u = fminf(w / 2, room) ;
        pad_r = u * 0.40f;
        pad_cx = w * 0.29f; pad_cy = top + room * 0.52f;
        ok_r = u * 0.20f;
        ok_cx = w * 0.76f; ok_cy = pad_cy;
    } else {                                        /* landscape: screen in the middle */
        float s = fminf(w * 0.5f / LCD_WIDTH, h * 0.94f / LCD_HEIGHT);
        int sw = (int)(LCD_WIDTH * s), sh = (int)(LCD_HEIGHT * s);
        lcd_rect = (SDL_Rect){ (int)(w - sw) / 2, (int)(h - sh) / 2, sw, sh };
        float side = lcd_rect.x;
        pad_r = fminf(side * 0.40f, h * 0.30f);
        pad_cx = side / 2; pad_cy = h * 0.55f;
        ok_r = pad_r * 0.5f;
        ok_cx = w - side / 2; ok_cy = pad_cy;
    }
    int bw = (int)(ok_r * 1.6f), bh = (int)(ok_r * 0.7f);
    back_rect = (SDL_Rect){ (int)(ok_cx - bw / 2), (int)(ok_cy - ok_r * 2.3f - bh / 2), bw, bh };
}

/* ---- input: a queue of Rockbox button events built from touches/keys ---- */
static long q[64];
static int qh, qt;
static int held;                         /* buttons down now (all sources) */
static int touch_btn[16]; static SDL_FingerID touch_id[16]; static int ntouch;
static int key_btn;                      /* buttons held from the keyboard */
static int mouse_btn;
static Uint32 press_ms[8], next_rep[8];

static void q_push(long e) { int n = (qh + 1) & 63; if (n != qt) { q[qh] = e; qh = n; } }
static int bit_index(int b) { for (int i = 0; i < 8; i++) if (b == 1 << i) return i; return 0; }

static void set_held(int now)
{
    int down = now & ~held, up = held & ~now;
    Uint32 t = SDL_GetTicks();
    for (int b = 1; b <= BUTTON_POWER; b <<= 1) {
        if (down & b) { q_push(b); press_ms[bit_index(b)] = t; next_rep[bit_index(b)] = t + REPEAT_START * 10; }
        if (up & b) q_push(b | BUTTON_REL);
    }
    held = now;
}

static int hit(float x, float y)
{
    float dx = x - pad_cx, dy = y - pad_cy, d = sqrtf(dx * dx + dy * dy);
    if (d < pad_r * 1.25f && d > pad_r * 0.18f) {
        if (fabsf(dx) > fabsf(dy)) return dx > 0 ? BUTTON_RIGHT : BUTTON_LEFT;
        return dy > 0 ? BUTTON_DOWN : BUTTON_UP;
    }
    dx = x - ok_cx; dy = y - ok_cy;
    if (dx * dx + dy * dy < ok_r * ok_r * 1.7f) return BUTTON_SELECT;
    SDL_Point p = { (int)x, (int)y };
    SDL_Rect br = { back_rect.x - 10, back_rect.y - 10, back_rect.w + 20, back_rect.h + 20 };
    if (SDL_PointInRect(&p, &br)) return BUTTON_POWER;
    return 0;
}

static void touches_changed(void)
{
    int m = key_btn | mouse_btn;
    for (int i = 0; i < ntouch; i++) m |= touch_btn[i];
    set_held(m);
}

static int keymap(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: case SDLK_w: return BUTTON_UP;
    case SDLK_DOWN: case SDLK_s: return BUTTON_DOWN;
    case SDLK_LEFT: case SDLK_a: return BUTTON_LEFT;
    case SDLK_RIGHT: case SDLK_d: return BUTTON_RIGHT;
    case SDLK_RETURN: case SDLK_SPACE: case SDLK_KP_ENTER: return BUTTON_SELECT;
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: return BUTTON_POWER;
    }
    return 0;
}

static void present(void);
extern void pet_save(void) __attribute__((weak));

static void save_now(void) { if (!in_game && pet_save) pet_save(); }

static void pump(void)
{
    SDL_Event e;
    bool redraw = false;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT:
        case SDL_APP_TERMINATING:
            save_now();
            SDL_Quit();
            exit(0);
        case SDL_APP_WILLENTERBACKGROUND:
            save_now();
            break;
        case SDL_WINDOWEVENT:
            layout(); redraw = true;
            break;
        case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET:
            redraw = true;
            break;
        case SDL_KEYDOWN:
            if (!e.key.repeat) { key_btn |= keymap(e.key.keysym.sym); touches_changed(); redraw = true; }
            break;
        case SDL_KEYUP:
            key_btn &= ~keymap(e.key.keysym.sym); touches_changed(); redraw = true;
            break;
        case SDL_FINGERDOWN: case SDL_FINGERMOTION: {
            float x = e.tfinger.x * win_w, y = e.tfinger.y * win_h;
            int i; for (i = 0; i < ntouch; i++) if (touch_id[i] == e.tfinger.fingerId) break;
            if (i == ntouch && ntouch < 16) { touch_id[ntouch] = e.tfinger.fingerId; ntouch++; }
            if (i < 16) touch_btn[i] = hit(x, y);
            touches_changed(); redraw = true;
            break; }
        case SDL_FINGERUP:
            for (int i = 0; i < ntouch; i++)
                if (touch_id[i] == e.tfinger.fingerId) {
                    ntouch--; touch_id[i] = touch_id[ntouch]; touch_btn[i] = touch_btn[ntouch]; break;
                }
            touches_changed(); redraw = true;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (e.button.which != SDL_TOUCH_MOUSEID) { mouse_btn = hit(e.button.x, e.button.y); touches_changed(); redraw = true; }
            break;
        case SDL_MOUSEBUTTONUP:
            if (e.button.which != SDL_TOUCH_MOUSEID) { mouse_btn = 0; touches_changed(); redraw = true; }
            break;
        }
    }
    Uint32 t = SDL_GetTicks();                     /* held buttons repeat like on the player */
    for (int i = 0; i < 8; i++)
        if ((held & (1 << i)) && (Sint32)(t - next_rep[i]) >= 0) {
            q_push((1 << i) | BUTTON_REPEAT);
            next_rep[i] = t + REPEAT_EVERY;
        }
    if (redraw) present();
}

/* ---- drawing the frame and the controls ---- */
static void fill_circle(float cx, float cy, float r, SDL_Color c)
{
    SDL_Vertex v[66]; int idx[192], n = 32;
    v[0] = (SDL_Vertex){ { cx, cy }, c, { 0, 0 } };
    for (int i = 0; i <= n; i++) {
        float a = i * 6.2831853f / n;
        v[i + 1] = (SDL_Vertex){ { cx + r * cosf(a), cy + r * sinf(a) }, c, { 0, 0 } };
    }
    for (int i = 0; i < n; i++) { idx[i * 3] = 0; idx[i * 3 + 1] = i + 1; idx[i * 3 + 2] = i + 2; }
    SDL_RenderGeometry(ren, NULL, v, n + 2, idx, n * 3);
}
static void tri(float x1, float y1, float x2, float y2, float x3, float y3, SDL_Color c)
{
    SDL_Vertex v[3] = { { { x1, y1 }, c, { 0, 0 } }, { { x2, y2 }, c, { 0, 0 } }, { { x3, y3 }, c, { 0, 0 } } };
    SDL_RenderGeometry(ren, NULL, v, 3, NULL, 0);
}
static void rrect(SDL_Rect r, SDL_Color c)
{
    float rad = r.h / 2.0f;
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, 255);
    SDL_Rect mid = { (int)(r.x + rad), r.y, (int)(r.w - 2 * rad), r.h };
    SDL_RenderFillRect(ren, &mid);
    fill_circle(r.x + rad, r.y + rad, rad, c);
    fill_circle(r.x + r.w - rad, r.y + rad, rad, c);
}

static const SDL_Color BG = { 0x3b, 0x2a, 0x1e, 255 }, BEZEL = { 0x24, 0x19, 0x12, 255 },
    CREAM = { 0xf6, 0xe7, 0xc8, 255 }, CREAM_DN = { 0xd9, 0xc3, 0x98, 255 }, BROWN = { 0x6b, 0x45, 0x2a, 255 },
    ORANGE = { 0xe8, 0x7a, 0x2c, 255 }, ORANGE_DN = { 0xb8, 0x5a, 0x1c, 255 }, WHITE = { 0xff, 0xf8, 0xee, 255 };

static void draw_controls(void)
{
    float r = pad_r, arm = r * 0.36f;
    SDL_Color sh = BEZEL;
    fill_circle(pad_cx, pad_cy + r * 0.05f, r * 1.08f, sh);
    /* the cross */
    SDL_SetRenderDrawColor(ren, CREAM.r, CREAM.g, CREAM.b, 255);
    SDL_FRect h = { pad_cx - r, pad_cy - arm, 2 * r, 2 * arm }, v = { pad_cx - arm, pad_cy - r, 2 * arm, 2 * r };
    SDL_RenderFillRectF(ren, &h); SDL_RenderFillRectF(ren, &v);
    /* pressed arms go darker */
    SDL_SetRenderDrawColor(ren, CREAM_DN.r, CREAM_DN.g, CREAM_DN.b, 255);
    if (held & BUTTON_UP)    { SDL_FRect a = { pad_cx - arm, pad_cy - r, 2 * arm, r - arm }; SDL_RenderFillRectF(ren, &a); }
    if (held & BUTTON_DOWN)  { SDL_FRect a = { pad_cx - arm, pad_cy + arm, 2 * arm, r - arm }; SDL_RenderFillRectF(ren, &a); }
    if (held & BUTTON_LEFT)  { SDL_FRect a = { pad_cx - r, pad_cy - arm, r - arm, 2 * arm }; SDL_RenderFillRectF(ren, &a); }
    if (held & BUTTON_RIGHT) { SDL_FRect a = { pad_cx + arm, pad_cy - arm, r - arm, 2 * arm }; SDL_RenderFillRectF(ren, &a); }
    float t = arm * 0.55f, o = r * 0.68f;
    tri(pad_cx, pad_cy - o - t, pad_cx - t, pad_cy - o + t * 0.6f, pad_cx + t, pad_cy - o + t * 0.6f, BROWN);
    tri(pad_cx, pad_cy + o + t, pad_cx - t, pad_cy + o - t * 0.6f, pad_cx + t, pad_cy + o - t * 0.6f, BROWN);
    tri(pad_cx - o - t, pad_cy, pad_cx - o + t * 0.6f, pad_cy - t, pad_cx - o + t * 0.6f, pad_cy + t, BROWN);
    tri(pad_cx + o + t, pad_cy, pad_cx + o - t * 0.6f, pad_cy - t, pad_cx + o - t * 0.6f, pad_cy + t, BROWN);
    fill_circle(pad_cx, pad_cy, arm * 0.45f, CREAM_DN);
    /* OK */
    fill_circle(ok_cx, ok_cy + ok_r * 0.08f, ok_r * 1.08f, BEZEL);
    fill_circle(ok_cx, ok_cy, ok_r, (held & BUTTON_SELECT) ? ORANGE_DN : ORANGE);
    fill_circle(ok_cx - ok_r * 0.3f, ok_cy - ok_r * 0.3f, ok_r * 0.18f, WHITE);
    /* Back: a small pill with a left-pointing mark */
    rrect(back_rect, (held & BUTTON_POWER) ? CREAM_DN : CREAM);
    float bx = back_rect.x + back_rect.w / 2.0f, by = back_rect.y + back_rect.h / 2.0f, bt = back_rect.h * 0.25f;
    tri(bx - bt * 1.4f, by, bx + bt * 0.6f, by - bt, bx + bt * 0.6f, by + bt, BROWN);
}

static void present(void)
{
    SDL_SetRenderDrawColor(ren, BG.r, BG.g, BG.b, 255);
    SDL_RenderClear(ren);
    SDL_Rect bez = { lcd_rect.x - 6, lcd_rect.y - 6, lcd_rect.w + 12, lcd_rect.h + 12 };
    SDL_SetRenderDrawColor(ren, BEZEL.r, BEZEL.g, BEZEL.b, 255);
    SDL_RenderFillRect(ren, &bez);
    SDL_UpdateTexture(tex, NULL, fb, LCD_WIDTH * sizeof(fb_data));
    SDL_RenderCopy(ren, tex, NULL, &lcd_rect);
    draw_controls();
    SDL_RenderPresent(ren);
}

/* ---- the plugin API ---- */
static void h_update(void) { pump(); present(); }
static struct viewport *h_setvp(struct viewport *v) { (void)v; return &vp; }
static void h_font(int f) { (void)f; }
static void h_mode(int m) { (void)m; }
static int h_size(const unsigned char *s, int *w, int *h)
{
    int x = 0; for (; *s; s++) x += font_glyphs[*s].dw;
    if (w) *w = x;
    if (h) *h = FONT_H;
    return 0;
}
static void h_fg(unsigned c) { fgc = c; }
static void h_puts(int x, int y, const unsigned char *s)
{
    for (; *s; s++) {
        const int gw = font_glyphs[*s].w, gh = font_glyphs[*s].h;
        for (int r = 0; r < gh && r < 16; r++)
            for (int c = 0; c < gw && c < 16; c++)
                if (font_glyphs[*s].rows[r] & (0x8000 >> c)) {
                    int px = x + font_glyphs[*s].xo + c, py = y + FONT_ASCENT - font_glyphs[*s].yo - gh + r;
                    if (px >= 0 && px < LCD_WIDTH && py >= 0 && py < LCD_HEIGHT) fb[py * LCD_WIDTH + px] = fgc;
                }
        x += font_glyphs[*s].dw;
    }
}
static long h_get(int tmo)
{
    long until = tick + (tmo < 0 ? 0x3fffffff : tmo);
    for (;;) {
        pump();
        if (qh != qt) { long e = q[qt]; qt = (qt + 1) & 63; return e; }
        if (tmo == 0 || TIME_AFTER(tick, until) || tick == until) return BUTTON_NONE;
        SDL_Delay(5);
    }
}
static int h_status(void) { pump(); return held; }
static void h_clear(void) { pump(); qh = qt = 0; }
static long h_dflt_ex(long e, void (*cb)(void *), void *p) { (void)e; (void)cb; (void)p; return 0; }
static long h_dflt(long e) { (void)e; return 0; }
static unsigned h_sleep(unsigned t)
{
    long until = tick + t;
    do { pump(); SDL_Delay(t > 1 ? 5 : 1); } while (TIME_AFTER(until, tick));
    return 0;
}
static struct tm tmv;
static struct tm *h_time(void) { time_t t = time(NULL); localtime_r(&t, &tmv); return &tmv; }
static time_t h_mktime(struct tm *t) { return mktime(t); }
static void path(const char *p, char *o) { snprintf(o, 512, "%s%s", root, p); }
static int h_mkdir(const char *p) { char o[512]; path(p, o); return mkdir(o, 0777); }
static int h_open(const char *p, int fl, ...) { char o[512]; path(p, o); return open(o, fl, 0666); }
static size_t h_strlcpy(char *d, const char *s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l >= n ? n - 1 : l; memcpy(d, s, c); d[c] = 0; } return l; }
static size_t h_strlcat(char *d, const char *s, size_t n) { size_t l = strlen(d); return l + h_strlcpy(d + l, s, n > l ? n - l : 0); }
static int h_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static DIR *h_opendir(const char *p) { char o[512]; path(p, o); return opendir(o); }
static struct dirinfo h_dinfo(DIR *d, struct dirent *e) { (void)d; struct dirinfo i = { e->d_type == DT_DIR ? ATTR_DIRECTORY : 0 }; return i; }

/* ---- music: none in this build (the songs are too big for the app); the player finds no songs ---- */
static struct user_settings gset = { REPEAT_ALL, 8 };
static struct system_status gstat = { -20 };
static int h_vmin(int s) { (void)s; return -74; }
static int h_vmax(int s) { (void)s; return 6; }
static void h_sset(int s, int v) { (void)s; (void)v; }
static int h_astat(void) { return 0; }
static void h_anop(void) {}
static struct mp3entry *h_acur(void) { return NULL; }
static struct playlist_info plinfo;
static struct playlist_info *h_plcur(void) { return &plinfo; }
static int h_pltrack(struct playlist_info *p, int i, struct playlist_track_info *t) { (void)p; (void)i; (void)t; return -1; }
static int h_plamount(void) { return 0; }
static int h_plclear(struct playlist_info *p) { (void)p; return 0; }
static int h_plcreate(const char *a, const char *b) { (void)a; (void)b; return 0; }
static int h_ctxc(struct playlist_info *p, struct playlist_insert_context *c, int pos, bool qq, bool pr) { (void)p; (void)c; (void)pos; (void)qq; (void)pr; return 0; }
static void h_ctxr(struct playlist_insert_context *c) { (void)c; }
static int h_plins(struct playlist_info *p, const char *d, int pos, bool qq, bool rec, struct playlist_insert_context *c) { (void)p; (void)d; (void)pos; (void)qq; (void)rec; (void)c; return 0; }
static int h_plshuf(int seed, int start) { (void)seed; return start < 0 ? 0 : start; }
static void h_plstart(int i, unsigned long a, unsigned long b) { (void)i; (void)a; (void)b; }

/* ---- arcade games: "/.rockbox/rocks/games/fwf/NAME.rock" is libNAME.so ---- */
#define FWF_DIR "/.rockbox/rocks/games/fwf/"
static bool rock_name(const char *p, char *lib, size_t n)
{
    size_t l = strlen(p), dl = strlen(FWF_DIR);
    if (l <= dl + 5 || strncmp(p, FWF_DIR, dl) || strcmp(p + l - 5, ".rock")) return false;
    snprintf(lib, n, "lib%.*s.so", (int)(l - dl - 5), p + dl);
    return true;
}
static bool h_fexists(const char *p)
{
    char lib[128];
    if (rock_name(p, lib, sizeof lib)) {
        void *h = dlopen(lib, RTLD_NOW | RTLD_LOCAL);
        if (h) dlclose(h);
        return h != NULL;
    }
    char o[512]; path(p, o); return access(o, F_OK) == 0;
}
static int h_remove(const char *p) { char o[512]; path(p, o); return unlink(o); }
static void h_nop(void) {}
static int h_batt(void) { int pct = -1; SDL_GetPowerInfo(NULL, &pct); return pct < 0 ? 100 : pct; }
static bool h_chg(void) { return SDL_GetPowerInfo(NULL, NULL) == SDL_POWERSTATE_CHARGING; }
static bool h_plugged(void) { SDL_PowerState s = SDL_GetPowerInfo(NULL, NULL); return s == SDL_POWERSTATE_CHARGING || s == SDL_POWERSTATE_CHARGED; }
static void h_bright(int v) { (void)v; }

/* ---- beeps: a square wave on SDL audio ---- */
static SDL_AudioDeviceID adev;
static volatile int beep_left, beep_amp;
static float beep_phase, beep_step;
static void audio_cb(void *u, Uint8 *s, int len)
{
    (void)u;
    Sint16 *o = (Sint16 *)s; int n = len / 2;
    for (int i = 0; i < n; i++) {
        if (beep_left > 0) {
            o[i] = beep_phase < 0.5f ? beep_amp : -beep_amp;
            beep_phase += beep_step; if (beep_phase >= 1) beep_phase -= 1;
            beep_left--;
        } else o[i] = 0;
    }
}
static void h_beep(unsigned f, unsigned dur, unsigned amp)
{
    if (!adev || !f) return;
    SDL_LockAudioDevice(adev);
    beep_step = f / 22050.0f;
    beep_left = (int)(dur * 22050 / 1000);
    beep_amp = amp > 6000 ? 6000 : (int)amp * 2;
    SDL_UnlockAudioDevice(adev);
}

static const struct plugin_api api = {
    .lcd_update = h_update, .lcd_set_viewport = h_setvp, .lcd_setfont = h_font, .lcd_set_drawmode = h_mode,
    .lcd_getstringsize = h_size, .lcd_set_foreground = h_fg, .lcd_putsxy = h_puts, .screens = scrs,
    .button_get_w_tmo = h_get, .button_status = h_status, .button_clear_queue = h_clear,
    .default_event_handler_ex = h_dflt_ex, .default_event_handler = h_dflt, .sleep = h_sleep,
    .current_tick = &tick, .get_time = h_time, .mktime = h_mktime, .mkdir = h_mkdir, .open = h_open,
    .close = close, .read = read, .write = write, .memset = memset, .memmove = memmove,
    .strlcpy = h_strlcpy, .strlcat = h_strlcat, .strchr = strchr, .strrchr = strrchr, .strcmp = strcmp,
    .strcasecmp = strcasecmp, .strlen = strlen, .snprintf = h_snprintf, .srand = srand, .rand = rand,
    .qsort = qsort, .opendir = h_opendir, .closedir = closedir, .readdir = readdir, .dir_get_info = h_dinfo,
    .global_settings = &gset, .global_status = &gstat, .sound_min = h_vmin, .sound_max = h_vmax,
    .sound_set = h_sset, .audio_status = h_astat, .audio_stop = h_anop, .audio_pause = h_anop,
    .audio_resume = h_anop, .audio_next = h_anop, .audio_prev = h_anop, .audio_current_track = h_acur,
    .playlist_get_current = h_plcur, .playlist_get_track_info = h_pltrack, .playlist_amount = h_plamount,
    .playlist_remove_all_tracks = h_plclear, .playlist_create = h_plcreate,
    .playlist_insert_context_create = h_ctxc, .playlist_insert_context_release = h_ctxr,
    .playlist_insert_directory = h_plins, .playlist_shuffle = h_plshuf, .playlist_start = h_plstart,
    .file_exists = h_fexists, .remove = h_remove, .atoi = atoi, .strncmp = strncmp, .memcpy = memcpy,
    .reset_poweroff_timer = h_nop, .battery_level = h_batt, .charging_state = h_chg,
    .charger_inserted = h_plugged, .backlight_on = h_nop, .backlight_set_brightness = h_bright,
    .beep_play = h_beep,
};
const struct plugin_api *rb = &api;

int plugin_load(const char *p, const void *param)
{
    char lib[128];
    if (!rock_name(p, lib, sizeof lib)) return -1;
    void *h = dlopen(lib, RTLD_NOW | RTLD_LOCAL);
    if (!h) { SDL_Log("plugin_load %s: %s", lib, dlerror()); return -1; }
    void (*set_api)(const struct plugin_api *) = (void (*)(const struct plugin_api *))dlsym(h, "fwf_set_api");
    enum plugin_status (*start)(const void *) = (enum plugin_status (*)(const void *))dlsym(h, "plugin_start");
    int r = -1;
    if (set_api && start) {
        set_api(&api);
        in_game = true;
        qh = qt = 0;
        r = start(param);
        in_game = false;
    }
    dlclose(h);                   /* fresh statics next time, as a .rock gets */
    return r;
}

static Uint32 tick_cb(Uint32 iv, void *p) { (void)p; tick = SDL_GetTicks() / 10; return iv; }

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) < 0) return 1;
    const char *base = SDL_AndroidGetInternalStoragePath();
    if (!base) base = SDL_GetPrefPath("fwf", "woodland");
    snprintf(root, sizeof root, "%s/card", base ? base : ".");
    mkdir(root, 0777);
    { char m[600]; snprintf(m, sizeof m, "%s/Music", root); mkdir(m, 0777); }
    win = SDL_CreateWindow("Fox's Woodland Friends", 0, 0, 720, 1280, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_ALLOW_HIGHDPI);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, LCD_WIDTH, LCD_HEIGHT);
    SDL_DisableScreenSaver();
    layout();
    SDL_AudioSpec want = { .freq = 22050, .format = AUDIO_S16SYS, .channels = 1, .samples = 512, .callback = audio_cb }, got;
    adev = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    if (adev) SDL_PauseAudioDevice(adev, 0);
    tick = SDL_GetTicks() / 10;
    SDL_AddTimer(10, tick_cb, NULL);
    plugin_start(NULL);
    save_now();
    SDL_Quit();
    exit(0);
}
