/* Fox's Woodland Friends: "Leaf Tumble".
 * Coloured leaves tumble down a five-lane forest path. Catch them in the
 * pet's basket, toss one back, or drop it into the 5x5 bin and line up three
 * or more of a colour (a rainbow leaf is wild). Original game, art and code;
 * GPL-2.0-or-later like the rest of the tree.
 *
 * Keys (the device has five): UP/DOWN/LEFT/RIGHT/SELECT. SELECT opens the
 * pause menu; holding SELECT is power, so no hold-SELECT is ever used. */
#include "plugin.h"
#include "fox.h"

#define RESULT_DIR  "/.rockbox/woodland"
#define RESULT_PATH RESULT_DIR "/result.txt"
#define PET_PATH    RESULT_DIR "/pet.raw"

#define W 128
#define H 160
#define LANES     5
#define LW        24
#define X0        4
#define LEAF_W    20
#define LEAF_H    8
#define PATH_TOP  13
#define PET_Y     82                /* ground line: bottom of the path */
#define BIN_TOP   118
#define STACK_MAX 4
#define BIN_ROWS  5
#define MAXFALL   10
#define MAXMISS   5
#define FRAME     3                 /* ticks per game frame */
#define WILD      5
#define NCOL      6

static const uint32_t pal16[16] = {
    0x5c2c1e, 0xee8a3c, 0xfff4e4, 0x3c9650, 0x2c3268, 0xf4a9b8, 0xffffff, 0x9a8a80,
    0xf0a060, 0xe2c29a, 0x8a5236, 0xbfdcf0, 0xe0605a, 0xf0cc60, 0x7cc56a, 0x8a5ac8 };
static const uint32_t leaf_rgb[5] = { 0xe0605a, 0xf0cc60, 0x3c9650, 0x5a8ad8, 0x8a5ac8 };

static fb_data *fbp;
static int stride, font_h = 8;
static fb_data c_orange, c_cream, c_brown, c_green, c_navy, c_shadow, c_white, c_sel, c_tan;
static fb_data leaf_c[5], leaf_hi[5], leaf_lo[5];
static fb_data pet[32 * 32];
static fb_data pet_clear;           /* marks a transparent pixel */

struct fall { int y16, lane, kind; bool live; };
static struct fall fl[MAXFALL];
static int8_t stackv[STACK_MAX];
static int nstack, lane;
static int8_t bin[LANES][BIN_ROWS]; /* [column][row], row 0 at the bottom, -1 empty */
static uint8_t flash[LANES][BIN_ROWS];
static int score, best_score, wave, cleared, missed, frames, spawn_t, last_kind, shake;
static const char *msg;
static int msg_t;
static bool want_exit, usb_hit;

/* ----------------------------------------------------------------- drawing */

static fb_data rgb(uint32_t c) { return LCD_RGBPACK((c >> 16) & 255, (c >> 8) & 255, c & 255); }

static uint32_t mix(uint32_t a, uint32_t b, int t)      /* t/256 of b */
{
    uint32_t r = 0;
    for (int s = 16; s >= 0; s -= 8)
        r |= (((((a >> s) & 255) * (256 - t)) + (((b >> s) & 255) * t)) >> 8) << s;
    return r;
}

static void rect(int x, int y, int w, int h, fb_data c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    for (int j = 0; j < h; j++) {
        fb_data *p = fbp + (y + j) * stride + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

static void rrect(int x, int y, int w, int h, int r, fb_data c)
{
    static const signed char cut[4][3] = { {0}, {1}, {2, 1}, {3, 1, 1} };
    rect(x, y + r, w, h - 2 * r, c);
    for (int i = 0; i < r; i++) {
        rect(x + cut[r][i], y + i, w - 2 * cut[r][i], 1, c);
        rect(x + cut[r][i], y + h - 1 - i, w - 2 * cut[r][i], 1, c);
    }
}

static void panel(int x, int y, int w, int h, fb_data fill)
{
    rrect(x + 1, y + 2, w, h, 3, c_shadow);
    rrect(x, y, w, h, 3, c_brown);
    rrect(x + 1, y + 1, w - 2, h - 2, 2, fill);
}

static int text_w(const char *s) { int w, h; rb->lcd_getstringsize(s, &w, &h); return w; }
static void text(int x, int y, const char *s, fb_data c) { rb->lcd_set_foreground(c); rb->lcd_putsxy(x, y, s); }
static void text_c(int cx, int y, const char *s, fb_data c) { text(cx - text_w(s) / 2, y, s, c); }

static void gfx_init(void)
{
    struct viewport *vp;
    int w;
    rb->lcd_set_viewport(NULL);
    vp = *rb->screens[SCREEN_MAIN]->current_viewport;
    fbp = vp->buffer->fb_ptr;
    stride = vp->buffer->stride;
    rb->lcd_setfont(FONT_SYSFIXED);
    rb->lcd_set_drawmode(DRMODE_FG);
    rb->lcd_getstringsize("Wy", &w, &font_h);
    c_orange = rgb(pal16[1]); c_cream = rgb(pal16[2]); c_brown = rgb(pal16[0]);
    c_green = rgb(pal16[3]); c_navy = rgb(pal16[4]); c_shadow = rgb(0xc9a890);
    c_white = rgb(0xffffff); c_sel = rgb(0xfbc78a); c_tan = rgb(0xd0a060);
    for (int i = 0; i < 5; i++) {
        leaf_c[i] = rgb(leaf_rgb[i]);
        leaf_hi[i] = rgb(mix(leaf_rgb[i], 0xffffff, 110));
        leaf_lo[i] = rgb(mix(leaf_rgb[i], 0x2c1008, 110));
    }
    pet_clear = LCD_RGBPACK(248, 0, 248);
}

/* the pet: /.rockbox/woodland/pet.raw (32x32 RGB565 LE, 0xF81F clear) or the built-in fox */
static void load_pet(void)
{
    uint16_t raw[32 * 32];
    int fd = rb->open(PET_PATH, O_RDONLY);
    bool ok = false;
    if (fd >= 0) {
        ok = rb->read(fd, raw, sizeof(raw)) == (ssize_t)sizeof(raw);
        rb->close(fd);
    }
    for (int i = 0; i < 32 * 32; i++) {
        if (ok) {
            uint16_t v = raw[i];
            pet[i] = v == 0xF81F ? pet_clear
                   : LCD_RGBPACK(((v >> 11) & 31) << 3 | ((v >> 13) & 7), ((v >> 5) & 63) << 2 | ((v >> 9) & 3),
                                 (v & 31) << 3 | ((v >> 2) & 7));
        } else {
            int n = (fox_data[i >> 1] >> ((i & 1) * 4)) & 15;
            pet[i] = n == 15 ? pet_clear : rgb(pal16[n]);
        }
    }
}

static void draw_pet(int x, int y)
{
    for (int j = 0; j < 32; j++) {
        if (y + j < 0 || y + j >= H) continue;
        for (int i = 0; i < 32; i++) {
            fb_data v = pet[j * 32 + i];
            if (v != pet_clear && x + i >= 0 && x + i < W)
                fbp[(y + j) * stride + x + i] = v;
        }
    }
}

/* a leaf tile, 20x8: brown outline, bevelled colour, veins that flip as it tumbles */
static void leaf(int x, int y, int kind, int flip, bool white)
{
    rrect(x, y, LEAF_W, LEAF_H, 2, c_brown);
    if (white) {
        rrect(x + 1, y + 1, LEAF_W - 2, LEAF_H - 2, 1, c_white);
        return;
    }
    if (kind == WILD) {
        for (int i = 0; i < 18; i++)
            rect(x + 1 + i, y + 1, 1, 6, leaf_c[(i / 3) % 5]);
        rect(x + 1, y + 1, 1, 1, c_brown); rect(x + 18, y + 1, 1, 1, c_brown);
        rect(x + 1, y + 6, 1, 1, c_brown); rect(x + 18, y + 6, 1, 1, c_brown);
        rect(x + 3, y + 1, 14, 1, c_white);
        return;
    }
    rrect(x + 1, y + 1, LEAF_W - 2, LEAF_H - 2, 1, leaf_c[kind]);
    rect(x + 3, y + 1, 14, 1, leaf_hi[kind]);
    rect(x + 3, y + 4, 14, 1, leaf_lo[kind]);                      /* midrib */
    for (int v = 0; v < 3; v++) {
        int vx = x + 6 + v * 4;
        if (flip) { rect(vx, y + 3, 1, 1, leaf_lo[kind]); rect(vx + 1, y + 5, 1, 1, leaf_lo[kind]); }
        else      { rect(vx + 1, y + 3, 1, 1, leaf_lo[kind]); rect(vx, y + 5, 1, 1, leaf_lo[kind]); }
    }
}

static int lane_x(int l) { return X0 + l * LW; }
static int stack_top(void) { return PET_Y - nstack * LEAF_H; }

static void draw_hud(void)
{
    char b[24];
    rect(0, 0, W, 13, c_cream);
    rect(0, 13, W, 1, c_brown);
    int ty = (13 - font_h) / 2;
    rb->snprintf(b, sizeof(b), "%d", score);
    text(3, ty, b, c_brown);
    rb->snprintf(b, sizeof(b), "Wave %d", wave);
    text_c(66, ty, b, c_orange);
    for (int i = 0; i < MAXMISS; i++)
        rrect(95 + i * 6, 4, 5, 5, 1, i < MAXMISS - missed ? c_green : c_shadow);
}

static void draw_game(bool show_flash)
{
    rect(0, 0, W, H, c_green);
    /* path */
    for (int l = 0; l < LANES; l++) {
        rect(lane_x(l), PATH_TOP + 1, LW, PET_Y - PATH_TOP - 1, l & 1 ? rgb(0xecd6b4) : rgb(0xf3e2c4));
        rect(lane_x(l), PATH_TOP + 1, 1, PET_Y - PATH_TOP - 1, rgb(0xd9bf96));
    }
    rect(lane_x(LANES), PATH_TOP + 1, 1, PET_Y - PATH_TOP - 1, rgb(0xd9bf96));
    for (int y = PATH_TOP + 6; y < PET_Y - 2; y += 14)                 /* pebbles */
        for (int l = 0; l < LANES; l++)
            rect(lane_x(l) + 4 + ((y * 7 + l * 11) % 15), y + (l * 5) % 7, 2, 1, rgb(0xd0b68c));
    rect(0, PET_Y, W, 1, rgb(0x2c7a3c));
    /* falling leaves */
    for (int i = 0; i < MAXFALL; i++) {
        if (!fl[i].live) continue;
        int y = fl[i].y16 >> 4;
        int wob = ((y >> 3) & 3) == 1 ? 1 : ((y >> 3) & 3) == 3 ? -1 : 0;
        leaf(lane_x(fl[i].lane) + 2 + wob, y, fl[i].kind, (y >> 2) & 1, false);
    }
    /* pet, basket and the stack of caught leaves */
    int cx = lane_x(lane) + LW / 2;
    draw_pet(cx - 16 + (shake & 1), PET_Y + 4);
    rrect(cx - 11, PET_Y, 22, 6, 2, c_brown);
    rect(cx - 10, PET_Y + 1, 20, 4, c_tan);
    for (int i = 0; i < 20; i += 4) { rect(cx - 10 + i, PET_Y + 1, 1, 4, c_brown); rect(cx - 8 + i, PET_Y + 3, 1, 1, c_brown); }
    for (int i = 0; i < nstack; i++)
        leaf(cx - LEAF_W / 2, PET_Y - (i + 1) * LEAF_H, stackv[i], 0, false);
    /* bin */
    rect(0, BIN_TOP - 1, W, 1, c_brown);
    rect(2, BIN_TOP, 2, H - BIN_TOP, c_brown);
    rect(W - 4, BIN_TOP, 2, H - BIN_TOP, c_brown);
    rect(0, BIN_TOP, 2, H - BIN_TOP, c_green);
    rect(W - 2, BIN_TOP, 2, H - BIN_TOP, c_green);
    for (int c = 0; c < LANES; c++) {
        rect(lane_x(c), BIN_TOP, LW, H - BIN_TOP, c & 1 ? rgb(0x363e7a) : c_navy);
        if (c == lane) rect(lane_x(c), BIN_TOP, LW, 1, c_orange);
        for (int r = 0; r < BIN_ROWS; r++)
            if (bin[c][r] >= 0)
                leaf(lane_x(c) + 2, H - (r + 1) * LEAF_H, bin[c][r], 0, show_flash && flash[c][r]);
    }
    draw_hud();
    if (msg_t > 0)
        text_c(W / 2, 30, msg, c_brown);
}

/* ------------------------------------------------------------------- input */

enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_REP = 0x100 };

static int getkey(int tmo)
{
    long ev = rb->button_get_w_tmo(tmo < 1 ? 1 : tmo);
    if (ev == BUTTON_NONE) return K_NONE;
    if (ev & SYS_EVENT) {
        if (rb->default_event_handler(ev) == SYS_USB_CONNECTED) {
            usb_hit = true;
            want_exit = true;
        }
        return K_NONE;
    }
    if (ev & BUTTON_REL) return K_NONE;
    int rep = (ev & BUTTON_REPEAT) ? K_REP : 0;
    switch (ev & ~BUTTON_REPEAT) {
    case BUTTON_UP:     return K_UP | rep;
    case BUTTON_DOWN:   return K_DOWN | rep;
    case BUTTON_LEFT:   return K_LEFT | rep;
    case BUTTON_RIGHT:  return K_RIGHT | rep;
    case BUTTON_SELECT: return rep ? K_NONE : K_OK;
    }
    return K_NONE;
}

/* ------------------------------------------------------------------ screens */

static void scene_bg(void)
{
    rect(0, 0, W, H, c_navy);
    rect(0, 0, W, 50, rgb(0x353c78));
    rect(0, 50, W, 40, rgb(0x2f366f));
    for (int i = 0; i < 14; i++)                                       /* stars */
        rect((i * 37 + 11) % 124 + 2, (i * 23 + 5) % 70 + 3, 1 + (i & 1), 1 + (i & 1), c_sel);
    rect(0, 112, W, 48, c_green);
    rect(0, 112, W, 2, rgb(0x2c7a3c));
}

static int menu(const char *title, const char *const *items, int n, bool bg_title)
{
    int sel = 0, h = 20 + n * 14, y = bg_title ? 100 : (H - h) / 2;
    if (bg_title) h = 8 + n * 14;
    for (;;) {
        if (want_exit) return -1;
        panel(14, y, W - 28, h, c_cream);
        if (!bg_title) text_c(W / 2, y + 5, title, c_orange);
        for (int i = 0; i < n; i++) {
            int iy = y + (bg_title ? 4 : 18) + i * 14;
            if (i == sel) rrect(18, iy, W - 36, 13, 2, c_sel);
            text_c(W / 2, iy + (13 - font_h) / 2, items[i], c_brown);
        }
        rb->lcd_update();
        int k = getkey(HZ / 5) & ~K_REP;
        if (k == K_UP) sel = (sel + n - 1) % n;
        else if (k == K_DOWN) sel = (sel + 1) % n;
        else if (k == K_OK) return sel;
    }
}

static void how_to(void)
{
    static const char *const l[] = {
        "Leaves tumble down", "the path. Catch them", "in your basket.", "",
        "LEFT/RIGHT  move", "UP    toss one back", "DOWN  drop in the bin", "",
        "Line up 3+ of a colour", "in the bin, any way.", "Rainbow leaf = wild.", "5 missed leaves = over." };
    for (;;) {
        rect(0, 0, W, H, c_navy);
        panel(3, 6, W - 6, 148, c_cream);
        text_c(W / 2, 11, "How to play", c_orange);
        for (int i = 0; i < 12; i++)
            text(9, 24 + i * 9, l[i], c_brown);
        text_c(W / 2, 141, "SELECT: back", c_green);
        rb->lcd_update();
        if (want_exit || (getkey(HZ / 4) & ~K_REP) == K_OK) return;
    }
}

static void title_bg(void)
{
    scene_bg();
    panel(8, 6, W - 16, 22, c_cream);
    text_c(W / 2, 8, "Fox's Woodland", c_brown);
    text_c(W / 2, 17, "LEAF TUMBLE", c_orange);
    static const uint8_t ly[5] = { 33, 41, 35, 43, 33 };
    for (int i = 0; i < 5; i++)
        leaf(6 + i * 23, ly[i], i, i & 1, false);
    draw_pet(48, 66);
    rrect(53, 62, 22, 6, 2, c_brown);
    rect(54, 63, 20, 4, c_tan);
    leaf(54, 54, WILD, 0, false);
}

/* ---------------------------------------------------------------- game core */

static void new_round(void)
{
    rb->memset(fl, 0, sizeof(fl));
    rb->memset(bin, -1, sizeof(bin));
    rb->memset(flash, 0, sizeof(flash));
    nstack = 0; lane = 2; score = 0; wave = 1; cleared = 0; missed = 0;
    frames = 0; spawn_t = 20; last_kind = 0; shake = 0; msg_t = 0;
#ifdef FWF_TEST /* host screenshots only: a bin that is one drop away from a clear */
    bin[0][0] = 0; bin[1][0] = WILD; bin[1][1] = 3; bin[3][0] = 2; bin[4][0] = 2; bin[4][1] = 1;
    stackv[0] = 3; stackv[1] = 0; nstack = 2; score = 120;
#endif
}

static int find_marks(uint8_t m[LANES][BIN_ROWS])
{
    static const int8_t dx[4] = { 1, 0, 1, 1 }, dy[4] = { 0, 1, 1, -1 };
    int n = 0;
    rb->memset(m, 0, LANES * BIN_ROWS);
    for (int c = 0; c < LANES; c++)
        for (int r = 0; r < BIN_ROWS; r++)
            for (int d = 0; d < 4; d++)
                for (int k = 0; k < 5; k++) {
                    int len = 0, x = c, y = r;
                    while (x >= 0 && x < LANES && y >= 0 && y < BIN_ROWS && (bin[x][y] == k || bin[x][y] == WILD)) {
                        len++; x += dx[d]; y += dy[d];
                    }
                    if (len >= 3)
                        for (int i = 0; i < len; i++)
                            m[c + dx[d] * i][r + dy[d] * i] = 1;
                }
    for (int c = 0; c < LANES; c++)
        for (int r = 0; r < BIN_ROWS; r++)
            n += m[c][r];
    return n;
}

static void gravity(void)
{
    for (int c = 0; c < LANES; c++) {
        int w = 0;
        for (int r = 0; r < BIN_ROWS; r++)
            if (bin[c][r] >= 0) bin[c][w++] = bin[c][r];
        while (w < BIN_ROWS) bin[c][w++] = -1;
    }
}

static void resolve(void)
{
    static char cm[16];
    int chain = 0, total = 0, n;
    while ((n = find_marks(flash)) > 0) {
        chain++; total += n;
        score += n * 10 * chain + (n > 3 ? (n - 3) * 10 : 0);
        cleared += n;
        for (int f = 0; f < 8; f++) {
            draw_game((f & 2) == 0);
            rb->lcd_update();
            rb->sleep(HZ / 25);
        }
        for (int c = 0; c < LANES; c++)
            for (int r = 0; r < BIN_ROWS; r++)
                if (flash[c][r]) bin[c][r] = -1;
        rb->memset(flash, 0, sizeof(flash));
        gravity();
        if (chain > 1) {
            rb->snprintf(cm, sizeof(cm), "Chain x%d!", chain);
            msg = cm; msg_t = 30;
        }
    }
    if (total >= 4 && missed > 0) {
        missed--;
        if (chain <= 1) { msg = "Nice! Leaf saved"; msg_t = 30; }
    }
    int nw = 1 + cleared / 10;
    if (nw > wave) { wave = nw; msg = "Faster!"; msg_t = 36; }
}

static void do_miss(void)
{
    missed++;
    shake = 6;
}

static void spawn(void)
{
    int cand[LANES], nc = 0;
    for (int l = 0; l < LANES; l++) {
        bool ok = true;
        for (int i = 0; i < MAXFALL; i++)
            if (fl[i].live && fl[i].lane == l && (fl[i].y16 >> 4) < PATH_TOP + 20) ok = false;
        if (ok) cand[nc++] = l;
    }
    if (!nc) return;
    for (int i = 0; i < MAXFALL; i++)
        if (!fl[i].live) {
            int r = rb->rand() % 100;
            fl[i].live = true;
            fl[i].lane = cand[rb->rand() % nc];
            fl[i].kind = r < 8 ? WILD : r < 38 ? last_kind : rb->rand() % 5;
            if (fl[i].kind != WILD) last_kind = fl[i].kind;
            fl[i].y16 = (PATH_TOP + 1) << 4;
            return;
        }
}

static void step(void)
{
    int speed = 7 + 2 * (wave - 1);
    if (speed > 38) speed = 38;
    frames++;
    if (shake) shake--;
    if (msg_t) msg_t--;
    if (--spawn_t <= 0) {
        spawn();
        spawn_t = 60 - wave * 4;
        if (spawn_t < 16) spawn_t = 16;
        spawn_t += rb->rand() % 10;
    }
    for (int i = 0; i < MAXFALL; i++) {
        if (!fl[i].live) continue;
        fl[i].y16 += speed;
        int bottom = (fl[i].y16 >> 4) + LEAF_H;
        if (fl[i].lane == lane) {
            if (bottom >= stack_top()) {
                fl[i].live = false;
                if (nstack < STACK_MAX) stackv[nstack++] = fl[i].kind;
                else do_miss();
            }
        } else if (bottom >= PET_Y) {
            fl[i].live = false;
            do_miss();
        }
    }
}

static void toss_back(void)
{
    if (!nstack) return;
    for (int i = 0; i < MAXFALL; i++)
        if (fl[i].live && fl[i].lane == lane && (fl[i].y16 >> 4) < PATH_TOP + 12) return;
    for (int i = 0; i < MAXFALL; i++)
        if (!fl[i].live) {
            fl[i].live = true; fl[i].lane = lane;
            fl[i].kind = stackv[--nstack];
            fl[i].y16 = (PATH_TOP + 1) << 4;
            return;
        }
}

static void drop_in_bin(void)
{
    int r = 0;
    if (!nstack) return;
    while (r < BIN_ROWS && bin[lane][r] >= 0) r++;
    if (r >= BIN_ROWS) { msg = "Column full!"; msg_t = 20; return; }
    bin[lane][r] = stackv[--nstack];
    resolve();
}

static bool bin_full(void)
{
    for (int c = 0; c < LANES; c++)
        if (bin[c][BIN_ROWS - 1] < 0) return false;
    return true;
}

/* 0 = play on, 1 = game over, 2 = quit plugin */
static int play(void)
{
    static const char *const pm[] = { "Resume", "How to play", "Quit" };
    long next;
    new_round();
    rb->button_clear_queue();
    next = *rb->current_tick + FRAME;
    for (;;) {
        step();
        draw_game(false);
        rb->lcd_update();
        if (missed >= MAXMISS || bin_full()) return 1;
        while (!TIME_AFTER(*rb->current_tick, next)) {
            int k = getkey((int)(next - *rb->current_tick));
            int b = k & ~K_REP;
            if (want_exit) return 2;
            if (b == K_LEFT && lane > 0) lane--;
            else if (b == K_RIGHT && lane < LANES - 1) lane++;
            else if (b == K_UP) toss_back();
            else if (b == K_DOWN) drop_in_bin();
            else if (b == K_OK) {
                for (;;) {
                    draw_game(false);
                    int s = menu("Paused", pm, 3, false);
                    if (s == 1) { how_to(); continue; }
                    if (s == 2 || s < 0) return 2;
                    break;
                }
                next = *rb->current_tick;
                rb->button_clear_queue();
            }
            if (missed >= MAXMISS) break;
        }
        next += FRAME;
        if (TIME_AFTER(*rb->current_tick, next + 4 * FRAME)) next = *rb->current_tick;
    }
}

static void game_over(void)
{
    char b[24];
    if (score > best_score) best_score = score;
    for (;;) {
        draw_game(false);
        panel(10, 38, W - 20, 70, c_cream);
        text_c(W / 2, 43, bin_full() ? "Bin is full!" : "Basket spilled!", c_orange);
        rb->snprintf(b, sizeof(b), "Score %d", score);
        text_c(W / 2, 60, b, c_brown);
        rb->snprintf(b, sizeof(b), "Best %d", best_score);
        text_c(W / 2, 72, b, c_brown);
        rb->snprintf(b, sizeof(b), "Coins +%d", score / 50 > 100 ? 100 : score / 50);
        text_c(W / 2, 84, b, c_green);
        text_c(W / 2, 96, "SELECT: continue", c_brown);
        rb->lcd_update();
        if (want_exit || (getkey(HZ / 4) & ~K_REP) == K_OK) return;
    }
}

static void write_result(void)
{
    char b[96];
    int coins = best_score / 50, happy = 5 + best_score / 100;
    if (coins > 100) coins = 100;
    if (happy > 15) happy = 15;
    rb->mkdir("/.rockbox");
    rb->mkdir(RESULT_DIR);
    int fd = rb->open(RESULT_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return;
    int n = rb->snprintf(b, sizeof(b), "coins=%d\nhappy=%d\ngame=tumble\nscore=%d\nlines=%d\n",
                         coins, happy, best_score, cleared);
    rb->write(fd, b, n);
    rb->close(fd);
}

enum plugin_status plugin_start(const void *param)
{
    static const char *const tm[] = { "Play", "How to play", "Quit" };
    (void)param;
    gfx_init();
    load_pet();
    rb->srand(*rb->current_tick);
    rb->memset(bin, -1, sizeof(bin));
    while (!want_exit) {
        title_bg();
        int s = menu("", tm, 3, true);
        if (s == 0) {
            int r = play();
            if (score > best_score) best_score = score;
            if (r == 1) game_over();
            if (r == 2) break;
        } else if (s == 1) {
            how_to();
        } else {
            break;
        }
    }
    write_result();
    return usb_hit ? PLUGIN_USB_CONNECTED : PLUGIN_OK;
}
