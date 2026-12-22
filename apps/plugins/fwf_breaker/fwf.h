/* Fox's Woodland Friends arcade: shared drawing, input, menu and result code.
 * Original code, GPL-2.0-or-later like the rest of the tree.
 * This file is kept identical in fwf_burrow/ and fwf_breaker/. */
#ifndef FWF_H
#define FWF_H
#include "plugin.h"

#define SAVE_DIR   "/.rockbox/woodland"
#define PET_RAW    SAVE_DIR "/pet.raw"
#define FRAME      (HZ / 25)
#define CLEAR_PX   0xF81F
#define FWF_USB    (-2)

static fb_data C_ORANGE, C_CREAM, C_BROWN, C_GREEN, C_NAVY, C_PINK, C_SAND, C_SKY,
               C_WHITE, C_GREY, C_SEL, C_RED, C_GOLD, C_DGREEN;
static fb_data *fbp;
static int fstride;
static int font_h = 8;
static bool fwf_usb;
static int fwf_dir = -1;          /* last d-pad press this frame: 0 up 1 right 2 down 3 left */
static bool fwf_sel;              /* SELECT pressed this frame (never repeats) */
static long fwf_lrhold;           /* tick until which LEFT/RIGHT counts as held */
static int fwf_lr;                /* -1 left, 0, +1 right */
static fb_data pet32[32 * 32];

static inline fb_data rgb(uint32_t c)
{
    return LCD_RGBPACK((c >> 16) & 255, (c >> 8) & 255, c & 255);
}

static inline void fwf_init(void)
{
    struct viewport *vp;
    int w;
    rb->lcd_set_viewport(NULL);
    vp = *rb->screens[SCREEN_MAIN]->current_viewport;
    fbp = vp->buffer->fb_ptr;
    fstride = vp->buffer->stride;
    rb->lcd_setfont(FONT_SYSFIXED);
    rb->lcd_set_drawmode(DRMODE_FG);
    rb->lcd_getstringsize((const unsigned char *)"Wy", &w, &font_h);
    C_ORANGE = rgb(0xee8a3c); C_CREAM = rgb(0xfff4e4); C_BROWN = rgb(0x5c2c1e);
    C_GREEN = rgb(0x3c9650);  C_NAVY = rgb(0x2c3268);  C_PINK = rgb(0xf4a9b8);
    C_SAND = rgb(0xc9a890);   C_SKY = rgb(0xbfdcf0);   C_WHITE = rgb(0xffffff);
    C_GREY = rgb(0x9a8a80);   C_SEL = rgb(0xfbc78a);   C_RED = rgb(0xd8483c);
    C_GOLD = rgb(0xf6c64a);   C_DGREEN = rgb(0x24683a);
    rb->mkdir(SAVE_DIR);
}

static inline void fwf_rect(int x, int y, int w, int h, fb_data c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_WIDTH) w = LCD_WIDTH - x;
    if (y + h > LCD_HEIGHT) h = LCD_HEIGHT - y;
    for (int j = 0; j < h; j++) {
        fb_data *p = fbp + (y + j) * fstride + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

static inline void fwf_px(int x, int y, fb_data c)
{
    if (x >= 0 && y >= 0 && x < LCD_WIDTH && y < LCD_HEIGHT) fbp[y * fstride + x] = c;
}

/* rectangle with the corner pixels clipped off (r = 1 or 2) */
static inline void fwf_rrect(int x, int y, int w, int h, int r, fb_data c)
{
    fwf_rect(x + r, y, w - 2 * r, h, c);
    fwf_rect(x, y + r, w, h - 2 * r, c);
    if (r > 1) {
        fwf_rect(x + 1, y + 1, 1, 1, c); fwf_rect(x + w - 2, y + 1, 1, 1, c);
        fwf_rect(x + 1, y + h - 2, 1, 1, c); fwf_rect(x + w - 2, y + h - 2, 1, 1, c);
    }
}

static inline void fwf_panel(int x, int y, int w, int h, fb_data fill)
{
    fwf_rrect(x, y, w, h, 2, C_BROWN);
    fwf_rrect(x + 1, y + 1, w - 2, h - 2, 2, fill);
}

static inline void fwf_text(int x, int y, const char *s, fb_data c)
{
    rb->lcd_set_foreground(c);
    rb->lcd_putsxy(x, y, (const unsigned char *)s);
}

static inline int fwf_tw(const char *s)
{
    int w, h;
    rb->lcd_getstringsize((const unsigned char *)s, &w, &h);
    return w;
}

static inline void fwf_textc(int cx, int y, const char *s, fb_data c)
{
    fwf_text(cx - fwf_tw(s) / 2, y, s, c);
}

/* ---------- the pet: /.rockbox/woodland/pet.raw or our own chibi fox ---------- */
static const char *const fox_art[16] = {
    "..bb........bb..", ".bobb......bbob.", ".bopb......bpob.", ".boooooooooooob.",
    "boooooooooooooob", "booeeooooooeeoob", "booeeooooooeeoob", "bppooccccccooppb",
    ".boccccnnccccob.", "..bocccccccccob.", "...bbbbbbbbbb...", "..boccccccccob..",
    "..bocccccccccob.", "..bocccbbcccob.o", "...bbooooooboooo", "....bbbbbbbbbbbb" };

static inline fb_data fox_col(char ch)
{
    switch (ch) {
    case 'b': return C_BROWN;
    case 'o': return C_ORANGE;
    case 'c': return C_CREAM;
    case 'p': return C_PINK;
    case 'n': return C_BROWN;
    case 'e': return C_NAVY;
    default:  return CLEAR_PX;
    }
}

static inline bool fwf_load_pet(void)
{
    bool ok = false;
    int fd = rb->open(PET_RAW, O_RDONLY);
    if (fd >= 0) {
        ok = rb->read(fd, pet32, sizeof(pet32)) == (ssize_t)sizeof(pet32);
        rb->close(fd);
    }
    if (!ok)
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++)
                pet32[y * 32 + x] = fox_col(fox_art[y / 2][x / 2]);
    return ok;
}

/* box-sample the 32x32 pet to size x size; CLEAR_PX = see-through */
static inline void fwf_pet_scaled(fb_data *dst, int size)
{
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            int x0 = x * 32 / size, x1 = (x + 1) * 32 / size;
            int y0 = y * 32 / size, y1 = (y + 1) * 32 / size;
            int n = 0, tot = 0, r = 0, g = 0, b = 0;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            for (int j = y0; j < y1 && j < 32; j++)
                for (int i = x0; i < x1 && i < 32; i++) {
                    fb_data v = pet32[j * 32 + i];
                    tot++;
                    if (v == CLEAR_PX) continue;
                    n++; r += (v >> 11) & 31; g += (v >> 5) & 63; b += v & 31;
                }
            if (n * 2 < tot || n == 0) dst[y * size + x] = CLEAR_PX;
            else dst[y * size + x] = (fb_data)(((r / n) << 11) | ((g / n) << 5) | (b / n));
        }
}

static inline void fwf_blit(int x, int y, int w, int h, const fb_data *img, bool flip)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            fb_data v = img[j * w + (flip ? w - 1 - i : i)];
            if (v != CLEAR_PX) fwf_px(x + i, y + j, v);
        }
}

/* ---------- input ---------- */
/* Collects events until the deadline. Sets fwf_dir / fwf_sel / fwf_lr. */
static inline void fwf_pump(long *deadline)
{
    long now = *rb->current_tick;
    if (TIME_AFTER(now, *deadline + 3 * FRAME)) *deadline = now;
    fwf_dir = -1; fwf_sel = false;
    do {
        long w = *deadline - *rb->current_tick;
        long ev = rb->button_get_w_tmo(w > 0 ? (int)w : 1);
        int k = (int)(ev & (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT | BUTTON_SELECT));
        if (ev == BUTTON_NONE) continue;
        if (ev & SYS_EVENT) k = 0;
        if (!k) {
            if (rb->default_event_handler(ev) == SYS_USB_CONNECTED) fwf_usb = true;
            continue;
        }
        if (ev & BUTTON_REL) {
            if (k & (BUTTON_LEFT | BUTTON_RIGHT)) fwf_lrhold = 0;
            continue;
        }
        if (k & BUTTON_SELECT) { if (!(ev & BUTTON_REPEAT)) fwf_sel = true; continue; }
        if (!(ev & BUTTON_REPEAT))
            fwf_dir = (k & BUTTON_UP) ? 0 : (k & BUTTON_RIGHT) ? 1 : (k & BUTTON_DOWN) ? 2 : 3;
        if (k & (BUTTON_LEFT | BUTTON_RIGHT)) {
            fwf_lrhold = *rb->current_tick + HZ / 8;
            fwf_lr = (k & BUTTON_LEFT) ? -1 : 1;
        }
    } while (TIME_AFTER(*deadline, *rb->current_tick) && !fwf_usb);
    {
        int st = rb->button_status();
        if (st & BUTTON_LEFT) fwf_lr = -1;
        else if (st & BUTTON_RIGHT) fwf_lr = 1;
        else if (!TIME_AFTER(fwf_lrhold, *rb->current_tick)) fwf_lr = 0;
    }
    *deadline += FRAME;
}

/* ---------- menus ---------- */
static inline void fwf_help(const char *title, const char *const *lines, int n)
{
    long dl = *rb->current_tick + FRAME;
    int h = 22 + n * (font_h + 1) + 14;
    int y = (LCD_HEIGHT - h) / 2;
    fwf_panel(4, y, LCD_WIDTH - 8, h, C_CREAM);
    fwf_textc(LCD_WIDTH / 2, y + 5, title, C_ORANGE);
    for (int i = 0; i < n; i++)
        fwf_text(10, y + 18 + i * (font_h + 1), lines[i], C_BROWN);
    fwf_textc(LCD_WIDTH / 2, y + h - font_h - 4, "[SELECT] back", C_GREY);
    rb->lcd_update();
    for (;;) {
        fwf_pump(&dl);
        if (fwf_usb || fwf_sel || fwf_dir >= 0) return;
    }
}

/* Panel menu; returns the chosen index, or FWF_USB. cy = vertical centre. */
static inline int fwf_menu(const char *title, const char *const *items, int n, int cy)
{
    long dl = *rb->current_tick + FRAME;
    int sel = 0, h = 20 + n * 15 + 4, y = cy - h / 2, x = 16, w = LCD_WIDTH - 32;
    for (;;) {
        fwf_panel(x, y, w, h, C_CREAM);
        fwf_textc(LCD_WIDTH / 2, y + 5, title, C_ORANGE);
        for (int i = 0; i < n; i++) {
            int iy = y + 19 + i * 15;
            if (i == sel) fwf_rrect(x + 5, iy - 1, w - 10, 13, 2, C_SEL);
            fwf_textc(LCD_WIDTH / 2, iy + 1, items[i], C_BROWN);
        }
        rb->lcd_update();
        do {
            fwf_pump(&dl);
            if (fwf_usb) return FWF_USB;
        } while (fwf_dir != 0 && fwf_dir != 2 && !fwf_sel);
        if (fwf_sel) return sel;
        sel = (fwf_dir == 0) ? (sel + n - 1) % n : (sel + 1) % n;
    }
}

/* ---------- best score + result contract ---------- */
static inline int fwf_read_int(const char *path)
{
    char b[16];
    int v = 0, fd = rb->open(path, O_RDONLY);
    if (fd < 0) return 0;
    int n = (int)rb->read(fd, b, sizeof(b) - 1);
    rb->close(fd);
    for (int i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    return v;
}

static inline void fwf_write_str(const char *path, const char *s)
{
    int fd = rb->open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return;
    rb->write(fd, s, rb->strlen(s));
    rb->close(fd);
}

/* The game's level counter, set by the game, reported for badges. */
static int *fwf_level_ptr;

/* Saves best score (best_NAME.txt) and writes result.txt. Returns the best. */
static inline int fwf_finish(const char *name, int score)
{
    char p[48], b[96];
    int best, coins = score / 50, happy = 5 + score / 150;
    if (coins > 100) coins = 100;
    if (happy > 15) happy = 15;
    rb->snprintf(p, sizeof(p), SAVE_DIR "/best_%s.txt", name);
    best = fwf_read_int(p);
    if (score > best) {
        best = score;
        rb->snprintf(b, sizeof(b), "%d\n", best);
        fwf_write_str(p, b);
    }
    rb->snprintf(b, sizeof(b), "coins=%d\nhappy=%d\ngame=%s\nlevel=%d\nscore=%d\n",
                 coins, happy, name, fwf_level_ptr ? *fwf_level_ptr : 0, score);
    fwf_write_str(SAVE_DIR "/result.txt", b);
    return best;
}

static inline int fwf_best(const char *name)
{
    char p[48];
    rb->snprintf(p, sizeof(p), SAVE_DIR "/best_%s.txt", name);
    return fwf_read_int(p);
}

#endif
