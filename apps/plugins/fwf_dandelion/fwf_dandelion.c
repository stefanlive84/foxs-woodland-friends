/* Dandelion Drift: the pet rides a floaty dandelion seed-pod through a sky of
 * drifting thistle puffs, puffing seeds that split them into tiny ones, while
 * a mischievous wind sprite pushes everything about. Original game,
 * GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"

#define GAME    "dandelion"
#define CLEAR_TXT "Sky clear!"
#define TOPY    12
#define BOT_Y   148
#define PH      (BOT_Y - TOPY)          /* play height in px */
#define NPUFF   24
#define NSEED   9
#define NFLUFF  10
#define NPOP    6

static const signed char sint[64] = {
    0,6,12,19,24,30,36,41,45,49,53,56,59,61,63,64,64,64,63,61,59,56,53,49,45,41,36,30,24,19,12,6,
    0,-6,-12,-19,-24,-30,-36,-41,-45,-49,-53,-56,-59,-61,-63,-64,-64,-64,-63,-61,-59,-56,-53,-49,-45,-41,-36,-30,-24,-19,-12,-6 };
static const int PR[4] = { 0, 3, 6, 10 };
static const int PSC[4] = { 0, 100, 50, 20 };
static const signed char SPX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
static const signed char SPY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

struct body { int x, y, vx, vy, s; };   /* 1/256 px */

static int score, lives, level, next_life, frame_no, best_shown;
static fb_data pet12[144], pet8[64];
static struct body ship, puff[NPUFF];
static int heading, thrust_t, cool, inv;
static struct { int x, y, vx, vy, life; } seed[NSEED];
static struct { int x, y, t; } fluff[NFLUFF];
static struct { int x, y, t, v; } pops[NPOP];
static struct { bool on; int x, y, dir, t; } wind;
static int wind_t;

static inline int iabs(int v) { return v < 0 ? -v : v; }
static inline int dirx(int a) { return sint[a & 63]; }
static inline int diry(int a) { return -sint[(a + 16) & 63]; }
static inline int wrapd(int d, int size)
{
    d %= size;
    if (d > size / 2) d -= size;
    if (d < -size / 2) d += size;
    return d;
}
static inline int wrapx(int x) { x %= LCD_WIDTH << 8; return x < 0 ? x + (LCD_WIDTH << 8) : x; }
static inline int wrapy(int y) { y %= PH << 8; return y < 0 ? y + (PH << 8) : y; }

static void add_score(int n)
{
    score += n;
    if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
}

static void init_assets(void)
{
    fwf_pet_scaled(pet12, 12);
    fwf_pet_scaled(pet8, 8);
}

static void add_pop(int x, int y, int v)
{
    for (int i = 0; i < NPOP; i++)
        if (pops[i].t == 0) { pops[i].x = x; pops[i].y = y; pops[i].t = 14; pops[i].v = v; return; }
}

static void spawn_puff(int x, int y, int vx, int vy, int s)
{
    for (int i = 0; i < NPUFF; i++)
        if (!puff[i].s) { puff[i].x = x; puff[i].y = y; puff[i].vx = vx; puff[i].vy = vy; puff[i].s = s; return; }
}

static int puffs_left(void)
{
    int n = 0;
    for (int i = 0; i < NPUFF; i++) if (puff[i].s) n++;
    return n;
}

static void load_level(int lv)
{
    int n = 2 + (lv - 1) / 2;
    if (n > 5) n = 5;
    for (int i = 0; i < NPUFF; i++) puff[i].s = 0;
    for (int i = 0; i < n; i++) {
        int a = (int)(rb->rand() & 63), sp = 110 + (int)(rb->rand() % 90) + lv * 10;
        int x, y;
        if (i & 1) { x = (int)(rb->rand() % (LCD_WIDTH - 40) + 20) << 8; y = ((rb->rand() & 1) ? 4 : PH - 4) << 8; }
        else { x = ((rb->rand() & 1) ? 4 : LCD_WIDTH - 4) << 8; y = (int)(rb->rand() % (PH - 40) + 20) << 8; }
        spawn_puff(x, y, dirx(a) * sp / 64, diry(a) * sp / 64, 3);
    }
    wind.on = false; wind_t = 500 + (int)(rb->rand() % 300);
}

static void reset_actors(void)
{
    ship.x = (LCD_WIDTH / 2) << 8; ship.y = (PH / 2) << 8; ship.vx = ship.vy = 0;
    heading = 0; thrust_t = 0; cool = 0; inv = 75;
    for (int i = 0; i < NSEED; i++) seed[i].life = 0;
    for (int i = 0; i < NFLUFF; i++) fluff[i].t = 0;
    for (int i = 0; i < NPOP; i++) pops[i].t = 0;
    /* shove puffs out of the arrival zone */
    for (int i = 0; i < NPUFF; i++)
        if (puff[i].s) {
            int dx = wrapd((puff[i].x - ship.x) >> 8, LCD_WIDTH), dy = wrapd((puff[i].y - ship.y) >> 8, PH);
            if (dx * dx + dy * dy < 30 * 30) {
                puff[i].x = wrapx(ship.x + (dx >= 0 ? 38 : -38) * 256);
                puff[i].y = wrapy(ship.y + (dy >= 0 ? 30 : -30) * 256);
            }
        }
}

static void split(int i)
{
    struct body p = puff[i];
    int s = p.s;
    puff[i].s = 0;
    add_score(PSC[s]);
    add_pop((p.x >> 8), (p.y >> 8) + TOPY, PSC[s]);
    if (s > 1) {
        int kx = -p.vy * 3 / 5 + (int)(rb->rand() % 21) - 10, ky = p.vx * 3 / 5 + (int)(rb->rand() % 21) - 10;
        int vx = p.vx * 5 / 4, vy = p.vy * 5 / 4;
        spawn_puff(p.x, p.y, vx + kx, vy + ky, s - 1);
        spawn_puff(p.x, p.y, vx - kx, vy - ky, s - 1);
    }
}

static int step(void)
{
    int hit = 0;
#ifdef SIM_BOT   /* host test only: turn to the nearest puff and puff seeds at it */
    {
        int bd = 1 << 30, bx = 0, by = 0, ba = 0, bs = -999999;
        for (int j = 0; j < NPUFF; j++)
            if (puff[j].s) {
                int dx = wrapd((puff[j].x - ship.x) >> 8, LCD_WIDTH), dy = wrapd((puff[j].y - ship.y) >> 8, PH);
                if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; bx = dx; by = dy; }
            }
        for (int a = 0; a < 64; a++) {
            int d = dirx(a) * bx + diry(a) * by;
            if (d > bs) { bs = d; ba = a; }
        }
        int df = (ba - heading) & 63;
        fwf_lr = df == 0 ? 0 : df < 32 ? 1 : -1;
        fwf_dir = (df < 4 || df > 60) && bd < 80 * 80 ? 2 : -1;
    }
#endif
    /* rotation, thrust, puffing */
    heading = (heading + 2 * fwf_lr) & 63;
    if (fwf_dir == 0) thrust_t = 6;
    if ((rb->button_status() & BUTTON_UP) || thrust_t > 0) {
        ship.vx += dirx(heading) * 14 / 64; ship.vy += diry(heading) * 14 / 64;
        if (thrust_t > 0) thrust_t--;
        if ((frame_no & 1) == 0)
            for (int i = 0; i < NFLUFF; i++)
                if (!fluff[i].t) {
                    fluff[i].x = (ship.x >> 8) - dirx(heading) / 6; fluff[i].y = (ship.y >> 8) - diry(heading) / 6;
                    fluff[i].t = 12; break;
                }
    }
    if (cool > 0) cool--;
    if (cool == 0 && (fwf_dir == 2 || (rb->button_status() & BUTTON_DOWN))) {
        for (int k = -1; k <= 1; k++) {
            int a = heading + 3 * k;
            for (int i = 0; i < NSEED; i++)
                if (!seed[i].life) {
                    seed[i].x = ship.x + dirx(a) * 9 * 4; seed[i].y = ship.y + diry(a) * 9 * 4;
                    seed[i].vx = dirx(a) * 56 + ship.vx; seed[i].vy = diry(a) * 56 + ship.vy;
                    seed[i].life = 17;
                    break;
                }
        }
        cool = 11;
    }
    /* wind sprite */
    if (wind.on) {
        wind.x += wind.dir * 3 / 2; wind.t++;
        if (wind.x < -16 || wind.x > LCD_WIDTH + 16) wind.on = false;
        else {
            int wy = wind.y + (sint[(wind.t >> 1) & 63] >> 4);
            if (iabs(wrapd((ship.y >> 8) - wy, PH)) < 26) ship.vx += wind.dir * 4;
            for (int i = 0; i < NPUFF; i++)
                if (puff[i].s && iabs(wrapd((puff[i].y >> 8) - wy, PH)) < 26) puff[i].vx += wind.dir * 2;
        }
    } else if (--wind_t <= 0) {
        wind.on = true; wind.dir = (rb->rand() & 1) ? 1 : -1; wind.t = 0;
        wind.x = wind.dir > 0 ? -14 : LCD_WIDTH + 14; wind.y = 16 + (int)(rb->rand() % (PH - 32));
        wind_t = 600 + (int)(rb->rand() % 400);
    }
    /* movement with gentle drag and wrap */
    ship.vx -= ship.vx / 32; ship.vy -= ship.vy / 32;
    ship.x = wrapx(ship.x + ship.vx); ship.y = wrapy(ship.y + ship.vy);
    for (int i = 0; i < NPUFF; i++)
        if (puff[i].s) {
            int sp2;
            puff[i].vx -= puff[i].vx / 64;      /* gusts fade away */
            puff[i].vy -= puff[i].vy / 64;
            sp2 = (puff[i].vx * puff[i].vx + puff[i].vy * puff[i].vy) >> 8;
            if (sp2 < 24) { puff[i].vx += puff[i].vx > 0 ? 3 : -3; puff[i].vy += puff[i].vy > 0 ? 3 : -3; }
            puff[i].x = wrapx(puff[i].x + puff[i].vx); puff[i].y = wrapy(puff[i].y + puff[i].vy);
        }
    for (int i = 0; i < NSEED; i++)
        if (seed[i].life) {
            seed[i].life--;
            seed[i].x = wrapx(seed[i].x + seed[i].vx / 4); seed[i].y = wrapy(seed[i].y + seed[i].vy / 4);
            for (int j = 0; j < NPUFF; j++)
                if (puff[j].s) {
                    int dx = wrapd((seed[i].x - puff[j].x) >> 8, LCD_WIDTH), dy = wrapd((seed[i].y - puff[j].y) >> 8, PH);
                    int r = PR[puff[j].s] + 1;
                    if (dx * dx + dy * dy <= r * r) { seed[i].life = 0; split(j); break; }
                }
            if (seed[i].life && wind.on) {
                int dx = (seed[i].x >> 8) - wind.x, dy = (seed[i].y >> 8) - wind.y;
                if (dx * dx + dy * dy < 36) {
                    seed[i].life = 0; wind.on = false; wind_t = 500;
                    add_score(50); add_pop(wind.x, wind.y + TOPY, 50);
                }
            }
        }
    for (int i = 0; i < NFLUFF; i++) if (fluff[i].t) fluff[i].t--;
    for (int i = 0; i < NPOP; i++) if (pops[i].t) pops[i].t--;
    if (inv > 0) inv--;
    else
        for (int j = 0; j < NPUFF; j++)
            if (puff[j].s) {
                int dx = wrapd((ship.x - puff[j].x) >> 8, LCD_WIDTH), dy = wrapd((ship.y - puff[j].y) >> 8, PH);
                int r = PR[puff[j].s] + 5;
                if (dx * dx + dy * dy < r * r) hit = 1;
            }
    if (puffs_left() == 0) return 2;
    return hit;
}

/* ---------- drawing ---------- */
static void disc(int cx, int cy, int r, fb_data c)
{
    for (int dy = -r; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r / 2) dx++;
        fwf_rect(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}

static void draw_puff(int cx, int cy, int s)
{
    int r = PR[s];
    disc(cx, cy, r, rgb(0xe8cdf0));
    disc(cx, cy, r * 2 / 3, rgb(0xa85aa8));
    for (int k = 0; k < 8; k++) {
        int d = r + 1 + (((frame_no >> 2) + k) & 1);
        fwf_px(cx + SPX[k] * d, cy + SPY[k] * d, rgb(0xd9a8e0));
        if (r >= 6) fwf_px(cx + SPX[k] * (d + 1), cy + SPY[k] * (d + 1), rgb(0xd9a8e0));
    }
    if (s == 3) {
        fwf_rect(cx - 4, cy - 2, 2, 3, C_NAVY); fwf_rect(cx + 3, cy - 2, 2, 3, C_NAVY);
        fwf_px(cx - 4, cy - 2, C_WHITE); fwf_px(cx + 3, cy - 2, C_WHITE);
        fwf_rect(cx - 2, cy + 3, 5, 1, C_PINK);
    } else if (s == 2) {
        fwf_px(cx - 2, cy - 1, C_NAVY); fwf_px(cx + 2, cy - 1, C_NAVY);
        fwf_px(cx - 2, cy, C_NAVY); fwf_px(cx + 2, cy, C_NAVY);
    }
}

static void draw_ship(int cx, int cy)
{
    int dx = dirx(heading), dy = diry(heading);
    fwf_rect(cx - (dx * -14) / 64 - 1, cy - (dy * -14) / 64 - 1, 3, 3, C_GREEN);   /* stalk */
    fwf_px(cx - dx * 10 / 64, cy - dy * 10 / 64, C_DGREEN);
    disc(cx, cy, 8, C_WHITE);
    for (int k = 0; k < 8; k++)
        fwf_px(cx + SPX[k] * 9, cy + SPY[k] * 9, ((frame_no >> 3) + k) & 1 ? C_WHITE : C_SKY);
    fwf_blit(cx - 6, cy - 6, 12, 12, pet12, false);
    disc(cx + dx * 12 / 64, cy + dy * 12 / 64, 2, C_GOLD);
    fwf_px(cx + dx * 12 / 64, cy + dy * 12 / 64, C_ORANGE);
}

static void draw_hud(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, TOPY, C_NAVY);
    rb->snprintf(b, sizeof(b), "%d", score);
    fwf_text(3, 2, b, C_CREAM);
    rb->snprintf(b, sizeof(b), "W%d", level);
    fwf_textc(62, 2, b, C_GOLD);
    for (int i = 0; i < lives; i++) fwf_blit(LCD_WIDTH - 10 - i * 9, 2, 8, 8, pet8, false);
    fwf_rect(0, BOT_Y, LCD_WIDTH, LCD_HEIGHT - BOT_Y, C_NAVY);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, BOT_Y + 2, b, C_SAND);
}

static void draw_scene(bool show_pet)
{
    for (int b = 0; b < 4; b++)
        fwf_rect(0, TOPY + b * (PH / 4), LCD_WIDTH, PH / 4 + 1,
                 b == 0 ? rgb(0x9fd0f0) : b == 1 ? rgb(0xb2dcf4) : b == 2 ? rgb(0xc6e6f8) : rgb(0xd8f0fa));
    for (int i = 0; i < 4; i++) {
        int cx = ((i * 71 + frame_no / 3) % (LCD_WIDTH + 50)) - 25, cy = TOPY + 14 + i * 31;
        disc(cx, cy, 5, C_WHITE); disc(cx + 7, cy + 1, 4, C_WHITE); disc(cx - 7, cy + 2, 3, C_WHITE);
    }
    for (int x = 0; x < LCD_WIDTH; x += 4) {
        int h = 3 + ((x * 7) % 5);
        fwf_rect(x, BOT_Y - h, 4, h, C_GREEN);
    }
    if (wind.on) {
        int wy = TOPY + wind.y + (sint[(wind.t >> 1) & 63] >> 4);
        for (int k = 0; k < 3; k++) {
            int tx = wind.x - wind.dir * (12 + k * 9 + ((wind.t >> 1) & 3));
            fwf_rect(tx, wy - 4 + k * 4, 7, 1, rgb(0x6aa8d8));
            fwf_rect(tx + wind.dir * 5, wy - 3 + k * 4, 2, 1, rgb(0x6aa8d8));
        }
        disc(wind.x, wy, 7, C_BROWN);
        disc(wind.x, wy, 6, C_CREAM);
        fwf_px(wind.x - 3, wy - 4, C_BROWN); fwf_px(wind.x + 3, wy - 4, C_BROWN); fwf_px(wind.x - 4, wy - 3, C_BROWN);   /* sly brows */
        fwf_rect(wind.x - 3, wy - 2, 2, 2, C_NAVY); fwf_rect(wind.x + 2, wy - 2, 2, 2, C_NAVY);
        fwf_rect(wind.x - 2, wy + 2, 5, 1, C_BROWN); fwf_px(wind.x + 3, wy + 1, C_BROWN);
        fwf_rect(wind.x + wind.dir * 5, wy + 1, 2, 2, C_PINK);   /* puffed cheek */
    }
    for (int i = 0; i < NFLUFF; i++)
        if (fluff[i].t) {
            fwf_px(fluff[i].x - (12 - fluff[i].t) / 3 + ((i & 1) ? 2 : 0), TOPY + fluff[i].y + (12 - fluff[i].t) / 4,
                   fluff[i].t > 5 ? C_WHITE : C_SKY);
        }
    for (int i = 0; i < NPUFF; i++)
        if (puff[i].s) {
            int cx = puff[i].x >> 8, cy = TOPY + (puff[i].y >> 8), r = PR[puff[i].s] + 3;
            for (int ox = -1; ox <= 1; ox++)
                for (int oy = -1; oy <= 1; oy++) {
                    int x = cx + ox * LCD_WIDTH, y = cy + oy * PH;
                    if (x + r < 0 || x - r >= LCD_WIDTH || y + r < TOPY || y - r >= BOT_Y) continue;
                    draw_puff(x, y, puff[i].s);
                }
        }
    for (int i = 0; i < NSEED; i++)
        if (seed[i].life) {
            int x = seed[i].x >> 8, y = TOPY + (seed[i].y >> 8);
            fwf_rect(x - 1, y - 1, 3, 3, C_WHITE);
            fwf_px(x - seed[i].vx / 800, y - seed[i].vy / 800, C_CREAM);
            fwf_px(x - seed[i].vx / 400, y - seed[i].vy / 400, C_SKY);
        }
    if (show_pet && (inv == 0 || ((frame_no >> 1) & 1))) {
        int cx = ship.x >> 8, cy = TOPY + (ship.y >> 8);
        for (int ox = -1; ox <= 1; ox++)
            for (int oy = -1; oy <= 1; oy++) {
                int x = cx + ox * LCD_WIDTH, y = cy + oy * PH;
                if (x + 15 < 0 || x - 15 >= LCD_WIDTH || y + 15 < TOPY || y - 15 >= BOT_Y) continue;
                draw_ship(x, y);
            }
    }
    for (int i = 0; i < NPOP; i++)
        if (pops[i].t > 0) {
            int t = 14 - pops[i].t, cx = pops[i].x, cy = pops[i].y;
            char b[8];
            fwf_px(cx - t, cy, C_GOLD); fwf_px(cx + t, cy, C_GOLD); fwf_px(cx, cy - t, C_GOLD); fwf_px(cx, cy + t, C_GOLD);
            fwf_px(cx - t / 2, cy - t / 2, C_WHITE); fwf_px(cx + t / 2, cy - t / 2, C_WHITE);
            fwf_px(cx - t / 2, cy + t / 2, C_WHITE); fwf_px(cx + t / 2, cy + t / 2, C_WHITE);
            rb->snprintf(b, sizeof(b), "%d", pops[i].v);
            fwf_text(cx - 6, cy - 4 - t, b, C_BROWN);
        }
    draw_hud();
}

static const char *const help_lines[] = {
    "LEFT/RIGHT: turn.", "UP: drift forward.", "DOWN: puff seeds.", "Thistle puffs split",
    "into small ones.", "Touch one and the", "pod gets bumped.", "Sky wraps around.",
    "Pop the wind sprite!", "SELECT = pause." };
#define HELP_N 10

static void title_screen(void)
{
    char b[24];
    for (int y = 0; y < LCD_HEIGHT; y += 8)
        fwf_rect(0, y, LCD_WIDTH, 8, y < 60 ? rgb(0x9fd0f0) : y < 100 ? rgb(0xb2dcf4) : rgb(0xc6e6f8));
    for (int x = 0; x < LCD_WIDTH; x += 4) fwf_rect(x, LCD_HEIGHT - 12 - ((x * 7) % 5), 4, 20, C_GREEN);
    fwf_panel(8, 8, LCD_WIDTH - 16, 36, C_CREAM);
    fwf_textc(LCD_WIDTH / 2 + 1, 13, "Dandelion", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, "Dandelion", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, "Drift", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, "Drift", C_ORANGE);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, 47, b, C_NAVY);
    frame_no = 0; heading = 12; inv = 0;
    draw_puff(24, 72, 3); draw_puff(100, 66, 2); draw_puff(110, 78, 1);
    draw_ship(60, 70);
    fwf_rect(76, 64, 2, 2, C_WHITE); fwf_rect(83, 61, 2, 2, C_WHITE); fwf_rect(90, 58, 2, 2, C_WHITE);
}

/* ---------- shared screens and game loop ---------- */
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

/* best score + result.txt (coins, happy, game, level, score) */
static void save_result(void)
{
    char b[96];
    int coins = score / 50, happy = 5 + score / 150;
    best_shown = fwf_finish(GAME, score);
    if (coins > 100) coins = 100;
    if (happy > 15) happy = 15;
    rb->snprintf(b, sizeof(b), "coins=%d\nhappy=%d\ngame=%s\nlevel=%d\nscore=%d\n",
                 coins, happy, GAME, level, score);
    fwf_write_str(SAVE_DIR "/result.txt", b);
}

/* returns 0 normal end, FWF_USB */
static int play(void)
{
    long dl;
    int r, st;
#ifndef SIM_LEVEL
#define SIM_LEVEL 1
#endif
    score = 0; lives = 3; level = SIM_LEVEL; next_life = 2500;
    rb->srand((unsigned)*rb->current_tick);
    for (;;) {
        load_level(level);
        reset_actors();
        frame_no = 0;
        draw_scene(true);
        banner("Get ready!", NULL);
        rb->lcd_update();
        wait_frames(35);
        dl = *rb->current_tick + FRAME;
        for (;;) {
            draw_scene(true);
            rb->lcd_update();
            fwf_pump(&dl);
            if (fwf_usb) return FWF_USB;
            if (fwf_sel) {
                static const char *const items[] = { "Resume", "How to play", "Quit" };
                for (;;) {
                    draw_scene(true);
                    r = fwf_menu("Paused", items, 3, 80);
                    if (r == FWF_USB) return FWF_USB;
                    if (r != 1) break;
                    draw_scene(true);
                    fwf_help("How to play", help_lines, HELP_N);
                    if (fwf_usb) return FWF_USB;
                }
                if (r == 2) { save_result(); return 0; }
                dl = *rb->current_tick + FRAME;
                continue;
            }
            frame_no++;
            st = step();
#ifdef SIM_CLEAR_AT
            if (level == SIM_LEVEL && frame_no == SIM_CLEAR_AT) st = 2;
#endif
#ifdef SIM_LOSE_AT
            if (frame_no % SIM_LOSE_AT == 0) st = 1;
#endif
            if (st == 2) {
                char b[24];
                add_score(100 * level);
                save_result();
                draw_scene(true);
                rb->snprintf(b, sizeof(b), "Score %d", score);
                banner(CLEAR_TXT, b);
                rb->lcd_update();
                wait_frames(60);
                level++;
                break;
            }
            if (st == 1) {
                for (int k = 0; k < 28 && !fwf_usb; k++) {
                    draw_scene((k >> 1) & 1);
                    rb->lcd_update();
                    fwf_pump(&dl);
                }
                if (fwf_usb) return FWF_USB;
                if (--lives < 0) {
                    char b[24];
                    lives = 0;
                    save_result();
                    draw_scene(false);
                    fwf_panel(10, 50, LCD_WIDTH - 20, 58, C_CREAM);
                    fwf_textc(LCD_WIDTH / 2, 56, "Game over", C_ORANGE);
                    rb->snprintf(b, sizeof(b), "Score %d", score);
                    fwf_textc(LCD_WIDTH / 2, 70, b, C_BROWN);
                    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
                    fwf_textc(LCD_WIDTH / 2, 82, b, C_BROWN);
                    fwf_textc(LCD_WIDTH / 2, 95, "[SELECT]", C_GREY);
                    rb->lcd_update();
                    do {
                        fwf_pump(&dl);
                        if (fwf_usb) return FWF_USB;
                    } while (!fwf_sel);
                    return 0;
                }
                reset_actors();
                frame_no = 0;
                draw_scene(true);
                banner("Oh no! Again", NULL);
                rb->lcd_update();
                wait_frames(30);
                dl = *rb->current_tick + FRAME;
            }
        }
    }
}

enum plugin_status plugin_start(const void *param)
{
    static const char *const items[] = { "Play", "How to play", "Quit" };
    int r, played = 0;
    (void)param;
    fwf_init();
    fwf_load_pet();
    best_shown = fwf_best(GAME);
    score = 0; level = 1;
    init_assets();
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
        r = play();
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        played = 1;
        break;
    }
    if (!played) save_result();
    return PLUGIN_OK;
}
