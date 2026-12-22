/* Caterpillar Patch: an original Fox's Woodland Friends arcade mini-game.
 * GENERATED from gen2/{top,body_caterpillar,bottom} - edit this file directly from now on.
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#define GAME "caterpillar"
#define T1 "Caterpillar"
#define T2 "Patch"
#define CLEAR_TXT "Patch cleared!"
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


#define OY      12
#define CW      8
#define COLS    16
#define ROWS    17
#define ZONE    12          /* first row of the pet's patch */
#define MAXSEG  14
#define MAXBF   8
#define NSEED   3
#define HELP_N  8

struct seg { signed char x, y, dx, dy, c; bool alive; };
struct bfly { int x, y, t, vx; };
struct seed { int x, y; bool on; };

static struct seg sg[MAXSEG];
static struct bfly bf[MAXBF];
static struct seed sd[NSEED];
static unsigned char mush[ROWS][COLS];
static int nseg, stepn, px, pl, inv;
/* beetle: bx px, brow row, bdir; spider: sx, sy px, svx, svy */
static int bx, brow, bdir, beetle_t, sx, sy, svx, svy, spider_t;
static bool beetle_on, spider_on;
static int wave_pts;

static const char *const help_lines[] = {
    "Stop the caterpillar", "winding down!", "LEFT/RIGHT: move", "UP: toss a seed (and",
    "hop up). DOWN hops", "down. Hits make", "butterflies! Mind the", "beetle + spider." };

static void g_init(void) { }

static int mush_count(void)
{
    int n = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) if (mush[y][x]) n++;
    return n;
}

static void spawn_wave_bugs(void)
{
    beetle_on = false; spider_on = false;
    beetle_t = 200 + (rb->rand() % 150);
    spider_t = level >= 2 ? 300 + (rb->rand() % 200) : 100000;
}

static void g_level(void)
{
    int len = 6 + level, singles = level / 2;
    if (len > 12) len = 12;
    if (len + singles > MAXSEG) singles = MAXSEG - len;
    stepn = 7 - level / 2;
    if (stepn < 3) stepn = 3;
    if (level == 1)
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++) mush[y][x] = 0;
    else
        for (int y = 0; y < ZONE; y++)
            for (int x = 0; x < COLS; x++) if (mush[y][x]) { mush[y][x] = 3; add_score(5); }
    while (mush_count() < 16)
        mush[1 + rb->rand() % (ZONE - 2)][rb->rand() % COLS] = 3;
    for (int i = 0; i < MAXSEG; i++) sg[i].alive = false;
    for (int i = 0; i < len; i++) {
        sg[i].x = -i; sg[i].y = 0; sg[i].dx = 1; sg[i].dy = 1; sg[i].c = 0; sg[i].alive = true;
    }
    for (int k = 0; k < singles; k++) {
        struct seg *s = &sg[len + k];
        s->x = COLS - 1 - k * 2; s->y = 1; s->dx = -1; s->dy = 1; s->c = 1 + k; s->alive = true;
    }
    nseg = len + singles;
    for (int i = 0; i < MAXBF; i++) bf[i].t = 0;
    for (int i = 0; i < NSEED; i++) sd[i].on = false;
    px = 60; pl = 0; inv = 40; wave_pts = 0;
    spawn_wave_bugs();
}

static void g_respawn(void)
{
    px = 60; pl = 0; inv = 70;
    for (int i = 0; i < NSEED; i++) sd[i].on = false;
    beetle_on = false; spider_on = false;
    beetle_t = 150; spider_t = level >= 2 ? 250 : 100000;
    for (int i = 0; i < MAXSEG; i++)           /* nudge anything in the patch back up */
        if (sg[i].alive && sg[i].y >= ZONE - 1) { sg[i].y = 2; sg[i].dy = 1; }
}

static void pop_bfly(int x, int y)
{
    for (int i = 0; i < MAXBF; i++)
        if (bf[i].t <= 0) { bf[i].x = x; bf[i].y = y; bf[i].t = 60; bf[i].vx = (rb->rand() & 1) ? 1 : -1; return; }
}

static int pet_y(void) { return OY + (ROWS - 1 - pl) * CW; }

static int g_step(void)
{
    int alive = 0;
    if (inv > 0) inv--;
    /* pet movement */
    if (fwf_lr) { px += fwf_lr * 3; if (px < 0) px = 0; if (px > LCD_WIDTH - CW) px = LCD_WIDTH - CW; }
    if (fwf_dir == 2 && pl > 0) pl--;
    if (fwf_dir == 0) {
        for (int i = 0; i < NSEED; i++)
            if (!sd[i].on) { sd[i].on = true; sd[i].x = px + CW / 2 - 1; sd[i].y = pet_y(); break; }
        if (pl < 2) pl++;
    }
    /* seeds */
    for (int i = 0; i < NSEED; i++) {
        struct seed *s = &sd[i];
        int cx, cy;
        if (!s->on) continue;
        s->y -= 6;
        if (s->y < OY) { s->on = false; continue; }
        cx = (s->x + 1) / CW; cy = (s->y - OY) / CW;
        if (cx < COLS && cy < ROWS && mush[cy][cx]) {
            if (--mush[cy][cx] == 0) add_score(5);
            add_score(1); s->on = false; continue;
        }
        for (int k = 0; k < MAXSEG; k++) {
            struct seg *g = &sg[k];
            if (!g->alive || g->x < 0) continue;
            if (s->x + 1 >= g->x * CW && s->x + 1 < g->x * CW + CW &&
                s->y >= OY + g->y * CW && s->y < OY + g->y * CW + CW) {
                bool head = (k == 0 || !sg[k - 1].alive || sg[k - 1].c != g->c);
                g->alive = false; s->on = false;
                add_score(head ? 50 : 20);
                pop_bfly(g->x * CW, OY + g->y * CW);
                if (g->y < ZONE) mush[g->y][g->x] = 3;
                break;
            }
        }
        if (s->on && beetle_on && iabs(s->x - bx - 4) < 6 && iabs(s->y - (OY + brow * CW) - 4) < 6) {
            beetle_on = false; add_score(100); s->on = false; pop_bfly(bx, OY + brow * CW);
            beetle_t = 400;
        }
        if (s->on && spider_on && iabs(s->x - sx - 4) < 7 && iabs(s->y - sy - 4) < 7) {
            spider_on = false; add_score(300); s->on = false; pop_bfly(sx, sy);
            spider_t = 500;
        }
    }
    /* caterpillar steps */
    if (frame_no % stepn == 0)
        for (int i = 0; i < MAXSEG; i++) {
            struct seg *g = &sg[i];
            int nx;
            if (!g->alive) continue;
            if (g->x < 0) { g->x++; continue; }
            nx = g->x + g->dx;
            if (nx < 0 || nx >= COLS || (g->y < ZONE && mush[g->y][nx])) {
                g->dx = -g->dx; g->y += g->dy;
                if (g->y >= ROWS) { g->y = ROWS - 2; g->dy = -1; }
                else if (g->dy < 0 && g->y < ZONE) { g->y = ZONE; g->dy = 1; }
            } else g->x = nx;
        }
    for (int i = 0; i < MAXSEG; i++) if (sg[i].alive) alive++;
    /* butterflies */
    for (int i = 0; i < MAXBF; i++)
        if (bf[i].t > 0) {
            bf[i].t--;
            bf[i].x += bf[i].vx; bf[i].y -= ((bf[i].t >> 2) & 1) ? 1 : 0;
            if (bf[i].t % 14 == 0) bf[i].vx = -bf[i].vx;
        }
    /* beetle: wanders along a row, nibbling mushrooms */
    if (!beetle_on && --beetle_t <= 0 && alive) {
        beetle_on = true; brow = 3 + rb->rand() % 7; bdir = (rb->rand() & 1) ? 1 : -1;
        bx = bdir > 0 ? -CW : LCD_WIDTH;
    }
    if (beetle_on) {
        if (frame_no & 1) bx += bdir;
        if (bx >= 0 && bx < LCD_WIDTH) mush[brow][(bx + 4) / CW] = 0;
        if (bx < -CW - 2 || bx > LCD_WIDTH + 2) { beetle_on = false; beetle_t = 300; }
    }
    /* spider: bounces around the patch */
    if (!spider_on && --spider_t <= 0 && alive) {
        spider_on = true; svx = (rb->rand() & 1) ? 1 : -1; svy = 1;
        sx = svx > 0 ? 0 : LCD_WIDTH - CW; sy = OY + ZONE * CW;
        spider_t = 560;
    }
    if (spider_on) {
        if (frame_no & 1) {
            sx += svx; sy += svy;
            if (sy > OY + (ROWS - 1) * CW) svy = -1;
            if (sy < OY + ZONE * CW - 8) svy = 1;
        }
        if ((frame_no % 9) == 0 && (rb->rand() & 3) == 0) svy = -svy;
        if (sx < -4 || sx > LCD_WIDTH - 4) { spider_on = false; spider_t = 400; }
    }
    /* clear? */
    if (!alive) {
        add_score(100 * level);
        return EV_CLEAR;
    }
    /* touching the pet */
    if (inv == 0) {
        int py = pet_y();
        for (int i = 0; i < MAXSEG; i++) {
            struct seg *g = &sg[i];
            if (g->alive && g->x >= 0 && iabs(g->x * CW - px) < 7 && iabs(OY + g->y * CW - py) < 7) return EV_DIED;
        }
        if (beetle_on && iabs(bx - px) < 7 && iabs(OY + brow * CW - py) < 7) return EV_DIED;
        if (spider_on && iabs(sx - px) < 7 && iabs(sy - py) < 7) return EV_DIED;
    }
    return EV_NONE;
}

/* ---------- drawing ---------- */
static void draw_mush(int x, int y, int hp)
{
    int w = 2 + hp * 2;                     /* 4, 6, 8 */
    int o = (CW - w) / 2;
    fwf_rect(x + 3, y + 5, 2, 3, C_CREAM);
    fwf_rrect(x + o, y + 1, w, 4, hp > 1 ? 2 : 1, C_RED);
    fwf_px(x + o + 1, y + 2, C_WHITE);
    if (hp == 3) fwf_px(x + 5, y + 3, C_WHITE);
    fwf_rect(x + o + (hp > 1), y + 5, w - 2 * (hp > 1), 1, C_BROWN);
}

static void draw_seg(struct seg *g, int i)
{
    int x = g->x * CW, y = OY + g->y * CW;
    bool head = (i == 0 || !sg[i - 1].alive || sg[i - 1].c != g->c);
    bool wob = ((frame_no / stepn + i) & 1) != 0;
    fb_data c = head ? C_PINK : ((i & 1) ? C_GREEN : rgb(0x6dbb62));
    fwf_rrect(x, y + (wob ? 0 : 1), 8, 7, 2, C_DGREEN);
    fwf_rrect(x + 1, y + (wob ? 0 : 1) + 1, 6, 5, 2, c);
    fwf_px(x + 1, y + 7, C_BROWN); fwf_px(x + 6, y + 7, C_BROWN);
    if (head) {
        int ex = g->dx > 0 ? 4 : 1;
        fwf_px(x + ex, y + 3, C_NAVY); fwf_px(x + ex + 1, y + 3, C_NAVY);
        fwf_px(x + (g->dx > 0 ? 5 : 2), y, C_BROWN);
    } else fwf_px(x + 3, y + 3, C_DGREEN);
}

static void draw_hud(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, OY, C_NAVY);
    rb->snprintf(b, sizeof(b), "%d", score);
    fwf_text(3, 2, b, C_CREAM);
    rb->snprintf(b, sizeof(b), "Wave %d", level);
    fwf_textc(70, 2, b, C_GOLD);
    for (int i = 0; i < lives; i++) fwf_blit(LCD_WIDTH - 10 - i * 9, 2, 8, 8, pet8, false);
    fwf_rect(0, OY + ROWS * CW, LCD_WIDTH, LCD_HEIGHT - OY - ROWS * CW, C_NAVY);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, OY + ROWS * CW + 2, b, C_SAND);
}

static void g_draw(bool show_pet)
{
    fwf_rect(0, OY, LCD_WIDTH, ROWS * CW, rgb(0xdff0c4));
    fwf_rect(0, OY + ZONE * CW, LCD_WIDTH, (ROWS - ZONE) * CW, rgb(0xc4e0a0));
    for (int y = 0; y < ZONE; y++)
        for (int x = 0; x < COLS; x++)
            if (mush[y][x]) draw_mush(x * CW, OY + y * CW, mush[y][x]);
    for (int i = 0; i < MAXSEG; i++)
        if (sg[i].alive && sg[i].x >= 0) draw_seg(&sg[i], i);
    for (int i = 0; i < MAXBF; i++)
        if (bf[i].t > 0) {
            int w = ((frame_no >> 1) & 1) ? 4 : 2;
            fwf_rect(bf[i].x + 4 - w, bf[i].y + 1, w, 4, C_PINK);
            fwf_rect(bf[i].x + 4, bf[i].y + 1, w, 4, C_SKY);
            fwf_rect(bf[i].x + 3, bf[i].y + 1, 2, 5, C_BROWN);
        }
    if (beetle_on) {
        int y = OY + brow * CW;
        fwf_rrect(bx, y + 1, 8, 7, 2, C_RED);
        fwf_rect(bx + 3, y + 1, 1, 7, C_NAVY);
        fwf_px(bx + 1, y + 3, C_NAVY); fwf_px(bx + 6, y + 5, C_NAVY);
        fwf_px(bx + (bdir > 0 ? 6 : 1), y + 2, C_WHITE);
        fwf_px(bx + ((frame_no >> 2) & 1), y + 8, C_BROWN);
    }
    if (spider_on) {
        int l = (frame_no >> 1) & 1;
        fwf_rrect(sx + 1, sy + 2, 6, 5, 2, C_NAVY);
        fwf_px(sx + 2, sy + 3, C_WHITE); fwf_px(sx + 5, sy + 3, C_WHITE);
        fwf_px(sx, sy + 2 + l, C_NAVY); fwf_px(sx, sy + 5 - l, C_NAVY);
        fwf_px(sx + 7, sy + 2 + l, C_NAVY); fwf_px(sx + 7, sy + 5 - l, C_NAVY);
        fwf_rect(sx + 4, OY + ZONE * CW - 8, 1, sy - (OY + ZONE * CW - 8) + 2, C_GREY);
    }
    for (int i = 0; i < NSEED; i++)
        if (sd[i].on) { fwf_rect(sd[i].x, sd[i].y, 2, 4, C_WHITE); fwf_px(sd[i].x, sd[i].y, C_GOLD); fwf_px(sd[i].x + 1, sd[i].y, C_GOLD); }
    if (show_pet && !(inv > 0 && ((frame_no >> 1) & 1)))
        fwf_blit(px - 1, pet_y() - 2, 10, 10, pet10, false);
    draw_hud();
}

static void g_title_art(void)
{
    fwf_blit(48, 48, 32, 32, pet_big, false);
    for (int i = 0; i < 5; i++) {
        fwf_rrect(8 + i * 8, 66, 8, 7, 2, C_DGREEN);
        fwf_rrect(9 + i * 8, 67, 6, 5, 2, i == 0 ? C_PINK : (i & 1) ? C_GREEN : rgb(0x6dbb62));
    }
    fwf_px(10, 69, C_NAVY); fwf_px(11, 69, C_NAVY);
    draw_mush(88, 64, 3); draw_mush(100, 70, 3);
    fwf_rect(108, 56, 4, 4, C_PINK); fwf_rect(112, 56, 4, 4, C_SKY);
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
