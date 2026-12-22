/* Pond Hop: an original Fox's Woodland Friends arcade mini-game.
 * GENERATED from gen2/{top,body_pondhop,bottom} - edit this file directly from now on.
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#define GAME "pondhop"
#define T1 "Pond"
#define T2 "Hop"
#define CLEAR_TXT "Burrows full!"
#include "fwf.h"

enum { EV_NONE, EV_DIED, EV_CLEAR };
static int score, lives, level, frame_no, next_life, best_shown;
static const char *die_msg = "Oh no! Again";
static fb_data pet10[100], pet8[64], pet_big[1024];
static inline int iabs(int v) { return v < 0 ? -v : v; }

static void add_score(int n)
{
    score += n;
    if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
}

/* best score + the full result contract */
static int finish(void)
{
    char b[96];
    int coins = score / 50, happy = 5 + score / 150;
    best_shown = fwf_finish(GAME, score);
    if (coins > 100) coins = 100;
    if (happy > 15) happy = 15;
    rb->snprintf(b, sizeof(b), "coins=%d\nhappy=%d\ngame=%s\nlevel=%d\nscore=%d\n",
                 coins, happy, GAME, level, score);
    fwf_write_str(SAVE_DIR "/result.txt", b);
    return best_shown;
}


#define RH      11
#define OY      12
#define NROW    13
#define HELP_N  8
enum { L_NONE, L_LOG, L_TURTLE, L_PAD, L_CART, L_DUCK };

struct lane { signed char type, dir; short spd, len, period, n; int off; };

static struct lane lane[NROW] = {
    { L_NONE, 0, 0, 0, 0, 0, 0 },
    { L_LOG, 1, 10, 40, 80, 3, 0 },
    { L_TURTLE, -1, 13, 30, 60, 4, 0 },
    { L_LOG, 1, 17, 28, 70, 3, 0 },
    { L_PAD, -1, 9, 12, 34, 6, 0 },
    { L_TURTLE, 1, 12, 20, 52, 4, 0 },
    { L_NONE, 0, 0, 0, 0, 0, 0 },
    { L_CART, -1, 14, 22, 70, 3, 0 },
    { L_DUCK, 1, 8, 20, 46, 4, 0 },
    { L_CART, 1, 20, 22, 80, 3, 0 },
    { L_DUCK, -1, 11, 20, 56, 4, 0 },
    { L_CART, -1, 16, 22, 64, 4, 0 },
    { L_NONE, 0, 0, 0, 0, 0, 0 },
};

static int pxf, pr, best_row, tleft, tmax, hopt, spdpct, nfill;
static bool filled[5];

static const char *const help_lines[] = {
    "Reach all 5 burrows!", "UP/DOWN hop a row,", "LEFT/RIGHT hop aside.",
    "Dodge carts + ducks,", "ride logs, turtles and", "lily pads (they sink",
    "sometimes!). Beat the", "timer bar. SELECT=pause" };

static void g_init(void) { }

static inline int slot_x(int i) { return 5 + i * 24; }

static int obj_x(int r, int k)
{
    const struct lane *l = &lane[r];
    int wl = l->n * l->period;
    int v = ((l->off >> 4) + k * l->period) % wl;
    if (v < 0) v += wl;
    return v - l->len;
}

/* 0 = floating, 1 = sinking (warning), 2 = under water */
static int sink_state(int r, int k)
{
    int t = lane[r].type, ph;
    if (t == L_TURTLE || (t == L_PAD && (k & 1))) {
        ph = (frame_no + k * 41 + r * 17) % 190;
        if (ph >= 160) return 2;
        if (ph >= 135) return 1;
    }
    return 0;
}

static int speed_of(int r) { return lane[r].spd * spdpct / 100; }

/* the object under x on a stream row, or -1 */
static int support(int r, int cx)
{
    const struct lane *l = &lane[r];
    for (int k = 0; k < l->n; k++) {
        int x = obj_x(r, k);
        if (cx >= x && cx < x + l->len && sink_state(r, k) < 2) return k;
    }
    return -1;
}

static void new_try(void)
{
    pxf = 59 * 16; pr = NROW - 1; best_row = pr; hopt = 0;
    tmax = 800 - 30 * level; if (tmax < 480) tmax = 480;
    tleft = tmax;
}

static void g_level(void)
{
    spdpct = 100 + 10 * (level - 1); if (spdpct > 220) spdpct = 220;
    nfill = 0;
    for (int i = 0; i < 5; i++) filled[i] = false;
    for (int r = 0; r < NROW; r++) lane[r].off = r * 977 % 1000 * 16;
    new_try();
}

static void g_respawn(void) { new_try(); }

static int g_step(void)
{
    int cx;
    for (int r = 0; r < NROW; r++) lane[r].off += lane[r].dir * speed_of(r);
    if (hopt > 0) hopt--;
    /* hop */
    if (fwf_dir >= 0) {
        int cx0 = (pxf >> 4) + 5;
        if (fwf_dir == 0) {
            if (pr == 1) {
                for (int i = 0; i < 5; i++)
                    if (!filled[i] && cx0 >= slot_x(i) + 1 && cx0 < slot_x(i) + 17) {
                        pr = 0; filled[i] = true; nfill++;
                        add_score(50 + tleft / 15);
                        if (nfill == 5) { add_score(200); return EV_CLEAR; }
                        new_try();
                        return EV_NONE;
                    }
            } else if (pr > 1) {
                pr--; hopt = 4;
                if (pr < best_row) { best_row = pr; add_score(10); }
            }
        } else if (fwf_dir == 2) {
            if (pr < NROW - 1) { pr++; hopt = 4; }
        } else if (fwf_dir == 1) {
            if ((pxf >> 4) < LCD_WIDTH - 12) pxf += 10 * 16;
            hopt = 4;
        } else {
            if ((pxf >> 4) > 2) pxf -= 10 * 16;
            hopt = 4;
        }
    }
    cx = (pxf >> 4) + 5;
    if (lane[pr].type >= L_LOG && lane[pr].type <= L_PAD) {
        int k = support(pr, cx);
        if (k < 0) { die_msg = "Splash!"; return EV_DIED; }
        pxf += lane[pr].dir * speed_of(pr);
        cx = (pxf >> 4) + 5;
        if (cx < 0 || cx >= LCD_WIDTH) { die_msg = "Swept away!"; return EV_DIED; }
    } else if (lane[pr].type >= L_CART) {
        const struct lane *l = &lane[pr];
        for (int k = 0; k < l->n; k++) {
            int x = obj_x(pr, k), p = pxf >> 4;
            if (p + 9 > x + 1 && p + 1 < x + l->len - 1) { die_msg = "Bonk! Again"; return EV_DIED; }
        }
    }
    if (--tleft <= 0) { die_msg = "Time's up!"; return EV_DIED; }
    return EV_NONE;
}

/* ---------- drawing ---------- */
static void draw_obj(int r, int k, int y)
{
    const struct lane *l = &lane[r];
    int x = obj_x(r, k), s = sink_state(r, k);
    fb_data wood = rgb(0xa5683a);
    switch (l->type) {
    case L_LOG:
        fwf_rrect(x, y + 1, l->len, 9, 2, C_BROWN);
        fwf_rrect(x + 1, y + 2, l->len - 2, 7, 2, wood);
        fwf_rect(x + 5, y + 4, l->len - 10, 1, rgb(0x8a5430));
        fwf_rect(x + 8, y + 7, l->len - 14, 1, rgb(0x8a5430));
        fwf_rect(x + 1, y + 3, 3, 5, rgb(0xd9a66a));
        fwf_rect(x + l->len - 4, y + 3, 3, 5, rgb(0xd9a66a));
        break;
    case L_TURTLE:
        for (int t = 0; t < l->len / 10; t++) {
            int tx = x + t * 10, ty = y + (s == 1 ? 3 : 1);
            if (s == 2) {
                fwf_rect(tx + 2, y + 5, 6, 1, C_WHITE);
                continue;
            }
            fwf_rrect(tx, ty + 2, 10, 7, 2, s ? rgb(0x2a7a5a) : C_DGREEN);
            fwf_rrect(tx + 2, ty + 3, 6, 5, 2, s ? rgb(0x4aa07a) : C_GREEN);
            fwf_px(tx + 4, ty + 5, C_GOLD); fwf_px(tx + 5, ty + 5, C_GOLD);
            fwf_rect(l->dir > 0 ? tx + 8 : tx - 1, ty + 3, 3, 3, C_GREEN);
            fwf_px(l->dir > 0 ? tx + 9 : tx, ty + 4, C_NAVY);
        }
        break;
    case L_PAD:
        if (s == 2) { fwf_rect(x + 3, y + 5, 6, 1, C_WHITE); break; }
        fwf_rrect(x, y + (s ? 3 : 1), 12, 9 - (s ? 2 : 0), 2, s ? rgb(0x4aa07a) : C_GREEN);
        fwf_rect(x + 6, y + (s ? 3 : 1), 6, 2, rgb(0x8fd0e8));
        if (!s && (k % 3) == 0) { fwf_px(x + 4, y + 4, C_PINK); fwf_px(x + 5, y + 4, C_PINK); fwf_px(x + 4, y + 5, C_WHITE); }
        break;
    case L_CART: {
        int w = (frame_no >> 2) & 1;
        fwf_rrect(x, y + 3, l->len, 5, 1, C_BROWN);
        fwf_rrect(x + 1, y + 1, l->len - 2, 4, 2, C_GOLD);
        fwf_rect(x + 3 + w, y + 2, 1, 2, rgb(0xd0a030)); fwf_rect(x + 9 - w, y + 1, 1, 2, rgb(0xd0a030));
        fwf_rect(x + 14 + w, y + 2, 1, 2, rgb(0xd0a030));
        fwf_rect(l->dir > 0 ? x + l->len : x - 3, y + 5, 3, 1, C_BROWN);
        fwf_rrect(x + 3, y + 7, 4, 4, 1, C_NAVY); fwf_rrect(x + l->len - 7, y + 7, 4, 4, 1, C_NAVY);
        fwf_px(x + 4, y + 8, C_CREAM); fwf_px(x + l->len - 6, y + 8, C_CREAM);
        break; }
    case L_DUCK:
        for (int t = 0; t < 2; t++) {
            int dx = x + t * 10, by = y + 3 + (((frame_no >> 2) + t) & 1);
            fwf_rrect(dx + 1, by + 2, 7, 5, 2, C_GOLD);
            fwf_rrect(dx + (l->dir > 0 ? 5 : 1), by - 1, 4, 4, 1, C_GOLD);
            fwf_rect(l->dir > 0 ? dx + 9 : dx, by + 1, 1, 1, C_ORANGE);
            fwf_px(l->dir > 0 ? dx + 7 : dx + 2, by, C_NAVY);
            fwf_rect(dx + 3, by + 7, 1, 1, C_ORANGE); fwf_rect(dx + 6, by + 7, 1, 1, C_ORANGE);
        }
        break;
    default: break;
    }
}

static void draw_hud(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, OY, C_NAVY);
    rb->snprintf(b, sizeof(b), "%d", score);
    fwf_text(3, 2, b, C_CREAM);
    rb->snprintf(b, sizeof(b), "Lv%d", level);
    fwf_textc(62, 2, b, C_GOLD);
    for (int i = 0; i < lives; i++) fwf_blit(LCD_WIDTH - 10 - i * 9, 2, 8, 8, pet8, false);
    fwf_rect(0, 155, LCD_WIDTH, 5, C_NAVY);
    fwf_rrect(3, 156, 122, 3, 1, C_GREY);
    if (tleft > 0) fwf_rrect(3, 156, 122 * tleft / tmax + 2, 3, 1, tleft * 4 < tmax ? C_RED : C_GREEN);
}

static void g_draw(bool show_pet)
{
    for (int r = 0; r < NROW; r++) {
        int y = OY + r * RH, t = lane[r].type;
        if (r == 0) {
            fwf_rect(0, y, LCD_WIDTH, RH, C_GREEN);
            for (int x = 0; x < LCD_WIDTH; x += 4) fwf_rect(x, y, 2, 2, C_DGREEN);
            for (int i = 0; i < 5; i++) {
                fwf_rrect(slot_x(i), y + 1, 18, RH - 1, 2, C_BROWN);
                fwf_rect(slot_x(i) + 2, y + 3, 14, RH - 3, rgb(0x3a1e14));
                if (filled[i]) fwf_blit(slot_x(i) + 4, y + 1, 10, 10, pet10, false);
            }
        } else if (t >= L_LOG && t <= L_PAD) {
            fwf_rect(0, y, LCD_WIDTH, RH, rgb(0x6cb4e0));
            for (int x = (r * 7) % 12; x < LCD_WIDTH; x += 12) fwf_rect(x, y + 2 + ((x + r) & 4), 4, 1, rgb(0x9fd2f0));
        } else if (t >= L_CART) {
            fwf_rect(0, y, LCD_WIDTH, RH, C_SAND);
            for (int x = 6; x < LCD_WIDTH; x += 20) fwf_rect(x, y + 5, 8, 1, rgb(0xe6d2c0));
        } else {
            fwf_rect(0, y, LCD_WIDTH, RH, rgb(0x7cc47c));
            for (int x = (r * 5) % 9; x < LCD_WIDTH; x += 9) { fwf_px(x, y + 3 + (x & 3), C_WHITE); fwf_px(x + 1, y + 3 + (x & 3), C_PINK); }
        }
        for (int k = 0; k < lane[r].n; k++) draw_obj(r, k, y);
    }
    if (show_pet) {
        int y = OY + pr * RH;
        fwf_blit((pxf >> 4), y + (hopt ? -1 : 1), 10, 10, pet10, false);
    }
    draw_hud();
}

static void g_title_art(void)
{
    fwf_rect(0, 56, LCD_WIDTH, 28, rgb(0x6cb4e0));
    fwf_rrect(10, 60, 40, 9, 2, C_BROWN); fwf_rrect(11, 61, 38, 7, 2, rgb(0xa5683a));
    fwf_rrect(78, 70, 12, 9, 2, C_GREEN); fwf_rrect(100, 62, 12, 9, 2, C_GREEN);
    fwf_px(104, 65, C_PINK);
    fwf_blit(48, 46, 32, 32, pet_big, false);
}

static void banner(const char *a, const char *b)
{
    fwf_panel(14, 66, LCD_WIDTH - 28, b ? 34 : 22, C_CREAM);
    fwf_textc(LCD_WIDTH / 2, 72, a, C_ORANGE);
    if (b) fwf_textc(LCD_WIDTH / 2, 72 + font_h + 4, b, C_BROWN);
}

static void wait_frames(int n)
{
    long dl = *rb->current_tick + FRAME;
    while (n-- > 0 && !fwf_usb) fwf_pump(&dl);
}

/* returns 0 normal end, FWF_USB */
static int run(void)
{
    long dl;
    int r;
    score = 0; lives = 3; level = 1; next_life = 2500;
    rb->srand((unsigned)*rb->current_tick);
    for (;;) {
        g_level();
        frame_no = 0;
        g_draw(true);
        banner("Get ready!", NULL);
        rb->lcd_update();
        wait_frames(35);
        dl = *rb->current_tick + FRAME;
        for (;;) {
            int ev;
            g_draw(true);
            rb->lcd_update();
            fwf_pump(&dl);
            if (fwf_usb) return FWF_USB;
            if (fwf_sel) {
                static const char *const items[] = { "Resume", "How to play", "Quit" };
                for (;;) {
                    g_draw(true);
                    r = fwf_menu("Paused", items, 3, 80);
                    if (r == FWF_USB) return FWF_USB;
                    if (r != 1) break;
                    g_draw(true);
                    fwf_help("How to play", help_lines, HELP_N);
                    if (fwf_usb) return FWF_USB;
                }
                if (r == 2) { finish(); return 0; }
                dl = *rb->current_tick + FRAME;
                continue;
            }
            frame_no++;
            ev = g_step();
            if (ev == EV_CLEAR) {
                char b[24];
                finish();
                g_draw(true);
                rb->snprintf(b, sizeof(b), "Score %d", score);
                banner(CLEAR_TXT, b);
                rb->lcd_update();
                wait_frames(60);
                level++;
                break;
            }
            if (ev == EV_DIED) {
                for (int k = 0; k < 28 && !fwf_usb; k++) {
                    g_draw((k >> 1) & 1);
                    rb->lcd_update();
                    fwf_pump(&dl);
                }
                if (fwf_usb) return FWF_USB;
                if (--lives < 0) {
                    char b[24];
                    int best;
                    lives = 0;
                    best = finish();
                    g_draw(false);
                    fwf_panel(10, 50, LCD_WIDTH - 20, 58, C_CREAM);
                    fwf_textc(LCD_WIDTH / 2, 56, "Game over", C_ORANGE);
                    rb->snprintf(b, sizeof(b), "Score %d", score);
                    fwf_textc(LCD_WIDTH / 2, 70, b, C_BROWN);
                    rb->snprintf(b, sizeof(b), "Best %d", best);
                    fwf_textc(LCD_WIDTH / 2, 82, b, C_BROWN);
                    fwf_textc(LCD_WIDTH / 2, 95, "[SELECT]", C_GREY);
                    rb->lcd_update();
                    do {
                        fwf_pump(&dl);
                        if (fwf_usb) return FWF_USB;
                    } while (!fwf_sel);
                    return 0;
                }
                g_respawn();
                frame_no = 0;
                g_draw(true);
                banner(die_msg, NULL);
                rb->lcd_update();
                wait_frames(30);
                dl = *rb->current_tick + FRAME;
            }
        }
    }
}

static void title_screen(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, C_NAVY);
    for (int i = 0; i < 24; i++)
        fwf_px((i * 53 + 7) % LCD_WIDTH, (i * 31 + 3) % 70, C_CREAM);
    for (int x = 0; x < LCD_WIDTH; x += 8) {
        fwf_rect(x, LCD_HEIGHT - 14, 8, 14, C_GREEN);
        fwf_rect(x, LCD_HEIGHT - 14, 8, 2, C_DGREEN);
    }
    fwf_panel(8, 8, LCD_WIDTH - 16, 36, C_CREAM);
    fwf_textc(LCD_WIDTH / 2 + 1, 13, T1, C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, T1, C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, T2, C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, T2, C_ORANGE);
    g_title_art();
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, 88, b, C_CREAM);
}

enum plugin_status plugin_start(const void *param)
{
    static const char *const items[] = { "Play", "How to play", "Quit" };
    int r, played = 0;
    (void)param;
    fwf_init();
    fwf_load_pet();
    best_shown = fwf_best(GAME);
    for (int i = 0; i < 1024; i++) pet_big[i] = pet32[i];
    fwf_pet_scaled(pet10, 10);
    fwf_pet_scaled(pet8, 8);
    g_init();
    for (;;) {
        title_screen();
        r = fwf_menu("Menu", items, 3, 118);
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        if (r == 1) {
            title_screen();
            fwf_help("How to play", help_lines, HELP_N);
            if (fwf_usb) return PLUGIN_USB_CONNECTED;
            continue;
        }
        if (r == 2) break;
        r = run();
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        played = 1;
        break;
    }
    if (!played) { level = 1; score = 0; finish(); }
    return PLUGIN_OK;
}
