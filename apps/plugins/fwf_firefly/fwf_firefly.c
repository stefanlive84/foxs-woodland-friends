/* Firefly Jar: glowing fireflies drift over the meadow and step down towards
 * the grass. The pet sends a soft jar-beam up to catch them; sleepy purple
 * ones drop nap dust. Original game, GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"

#define GAME    "firefly"
#define CLEAR_TXT "Wave clear!"
#define COLS    6
#define MAXR    4
#define FW      9           /* firefly sprite size */
#define FH      8
#define PW      14          /* pet sprite size */
#define PY      134
#define TOPY    12
#define BOT_Y   148
#define NBUSH   3
#define BW      11          /* bush blocks (2x2 px each) */
#define BH      5
#define BUSH_Y  112
#define MAXDUST 3

static const char *const ff_art[2][8] = {
  { "w.......w", "ww.bbb.ww", ".wbebebw.", "..bbbbb..", "...bbb...", "...ggg...", "..ggggg..", "...ggg..." },
  { ".........", "...bbb...", "..bebeb..", ".wbbbbbw.", "wwbbbbbww", "w.ggggg.w", "..ggggg..", "...ggg..." } };
static const char *const moth_art[2][6] = {
  { "wwv.....vww", "wwwv.o.vwww", ".wwvooovww.", "..wvooovw..", "....ooo....", ".....o....." },
  { "...........", ".wv.....vw.", "wwwvooovwww", ".wwvooovww.", "....ooo....", ".....o....." } };
static const signed char bobtab[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };

static int score, lives, level, next_life, frame_no, best_shown;
static fb_data ff_img[2][2][FW * FH], moth_img[2][11 * 6], pet14[PW * PW], pet8[64];
static bool alive[MAXR][COLS];
static int nrows, left_cnt, total_cnt, swx, swy, sdir, sacc, px, nap, beam_y, beam_x, drop_t;
static int moth_x, moth_dir, moth_t, caught;
static bool moth_on;
static unsigned char bush[NBUSH][BH][BW];
static const int bush_x[NBUSH] = { 14, 53, 92 };
static struct { int x, y; bool on; } dust[MAXDUST];
static struct { int x, y, t, v; } pops[6];

static void add_score(int n)
{
    score += n;
    if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
}

static inline bool purple(int r, int c) { return ((c + 2 * r + level) & 3) == 0; }
static inline int ffx(int c) { return swx + c * 16; }
static inline int ffy(int r, int c) { return swy + r * 12 + bobtab[((frame_no >> 2) + c * 3 + r * 5) & 7]; }

static void build_ff(fb_data *dst, const char *const *art, int rows, int cols,
                     fb_data b, fb_data g, fb_data w)
{
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++) {
            fb_data v;
            switch (art[y][x]) {
            case 'b': case 'o': v = b; break;
            case 'g': v = g; break;
            case 'w': case 'v': v = w; break;
            case 'e': v = C_NAVY; break;
            default: v = CLEAR_PX;
            }
            dst[y * cols + x] = v;
        }
}

static void init_assets(void)
{
    fwf_pet_scaled(pet14, PW);
    fwf_pet_scaled(pet8, 8);
    for (int f = 0; f < 2; f++) {
        build_ff(ff_img[0][f], ff_art[f], FH, FW, C_GOLD, rgb(0xfff2a0), rgb(0xe8f4ff));
        build_ff(ff_img[1][f], ff_art[f], FH, FW, rgb(0xb48ce0), rgb(0xe0c8ff), rgb(0xd8d0f0));
        build_ff(moth_img[f], moth_art[f], 6, 11, C_ORANGE, 0, C_CREAM);
    }
    for (int i = 0; i < 6; i++) /* moth wing edge in gold */
        for (int f = 0; f < 2; f++)
            for (int k = 0; k < 66; k++)
                if (moth_art[f][k / 11][k % 11] == 'v') moth_img[f][k] = C_GOLD;
}

static void load_level(int lv)
{
    int pat = lv % 3;
    nrows = lv > 1 ? 4 : 3;
    left_cnt = 0;
    for (int r = 0; r < MAXR; r++)
        for (int c = 0; c < COLS; c++) {
            bool a = r < nrows;
            if (pat == 1 && ((r + c) % 3) == 2) a = false;
            if (pat == 2 && (c == 0 || c == COLS - 1) && (r & 1)) a = false;
            alive[r][c] = a;
            if (a) left_cnt++;
        }
    total_cnt = left_cnt; caught = 0;
    for (int b = 0; b < NBUSH; b++)
        for (int r = 0; r < BH; r++)
            for (int c = 0; c < BW; c++) {
                int lo = r == 0 ? 3 : r == 1 ? 1 : 0, hi = BW - 1 - lo;
                bush[b][r][c] = (c >= lo && c <= hi);
            }
    moth_on = false; moth_t = 300 + (int)(rb->rand() & 127);
}

static void reset_actors(void)
{
    int w = level - 1 > 4 ? 4 : level - 1;
    swx = 20; swy = 24 + w * 4; sdir = 1; sacc = 0;
    px = (LCD_WIDTH - PW) / 2; nap = 0; beam_y = -1;
    drop_t = 60;
    for (int i = 0; i < MAXDUST; i++) dust[i].on = false;
    for (int i = 0; i < 6; i++) pops[i].t = 0;
    moth_on = false;
}

static void add_pop(int x, int y, int v)
{
    for (int i = 0; i < 6; i++)
        if (pops[i].t == 0) { pops[i].x = x; pops[i].y = y; pops[i].t = 14; pops[i].v = v; return; }
}

static void erode(int b, int r, int c)
{
    if (r < 0 || r >= BH) return;
    for (int k = -1; k <= 1; k++)
        if (c + k >= 0 && c + k < BW) bush[b][r][c + k] = 0;
}

static int step(void)
{
    int cmin = COLS, cmax = -1, lowest = -1, v16, steps;
    for (int r = 0; r < MAXR; r++)
        for (int c = 0; c < COLS; c++)
            if (alive[r][c]) {
                if (c < cmin) cmin = c;
                if (c > cmax) cmax = c;
                if (r > lowest) lowest = r;
            }
#ifdef SIM_BOT   /* host test only: aim under the lowest firefly and fire */
    for (int r = MAXR - 1, d = 0; r >= 0 && !d; r--)
        for (int c = 0; c < COLS && !d; c++)
            if (alive[r][c]) {
                int t = ffx(c) + FW / 2 - PW / 2;
                d = 1; fwf_lr = px < t - 2 ? 1 : px > t + 2 ? -1 : 0;
                fwf_dir = (fwf_lr == 0 && beam_y < 0) ? 0 : -1;
            }
#endif
    /* pet */
    if (nap > 0) nap--;
    else {
        px += 3 * fwf_lr;
        if (px < 0) px = 0;
        if (px > LCD_WIDTH - PW) px = LCD_WIDTH - PW;
        if ((fwf_dir == 0 || (rb->button_status() & BUTTON_UP)) && beam_y < 0) {
            beam_x = px + PW / 2; beam_y = PY - 8;
        }
    }
    /* swarm */
    if (left_cnt > 0) {
        v16 = 8 + level + (caught * 14) / total_cnt + (left_cnt == 1 ? 6 : 0);
        sacc += v16;
        steps = sacc >> 4; sacc &= 15;
        while (steps-- > 0) {
            if ((sdir > 0 && ffx(cmax) + FW + sdir > LCD_WIDTH - 2) ||
                (sdir < 0 && ffx(cmin) + sdir < 2)) { sdir = -sdir; swy += 6; }
            else swx += sdir;
        }
    }
    /* beam */
    if (beam_y >= 0) {
        beam_y -= 7;
        for (int r = 0; r < MAXR && beam_y >= 0; r++)
            for (int c = 0; c < COLS; c++)
                if (alive[r][c]) {
                    int x = ffx(c), y = ffy(r, c);
                    if (beam_x + 1 >= x && beam_x - 1 <= x + FW - 1 &&
                        beam_y + 7 >= y && beam_y <= y + FH - 1) {
                        int p = 10 * (2 - (r > 2 ? 2 : r) + 1);
                        alive[r][c] = false; left_cnt--; caught++;
                        add_score(p); add_pop(x, y, p);
                        beam_y = -1;
                        break;
                    }
                }
        if (beam_y >= 0 && moth_on && beam_x + 1 >= moth_x && beam_x - 1 <= moth_x + 10 &&
            beam_y + 7 >= 14 && beam_y <= 21) {
            int p = 100 * (1 + (int)(rb->rand() % 3));
            moth_on = false; add_score(p); add_pop(moth_x, 14, p); beam_y = -1;
        }
        if (beam_y >= 0 && beam_y < TOPY - 4) beam_y = -1;
    }
    /* moth */
    if (moth_on) {
        moth_x += moth_dir * 2;
        if (moth_x < -12 || moth_x > LCD_WIDTH + 1) moth_on = false;
    } else if (--moth_t <= 0) {
        moth_on = true; moth_dir = (rb->rand() & 1) ? 1 : -1;
        moth_x = moth_dir > 0 ? -11 : LCD_WIDTH;
        moth_t = 500 + (int)(rb->rand() % 300);
    }
    /* sleepy dust */
    if (--drop_t <= 0 && left_cnt > 0) {
        int n = 0, pick, slot = -1;
        drop_t = (80 - 5 * level > 30 ? 80 - 5 * level : 30) + (int)(rb->rand() % 20);
        for (int r = 0; r < MAXR; r++)
            for (int c = 0; c < COLS; c++) if (alive[r][c] && purple(r, c)) n++;
        for (int i = 0; i < MAXDUST; i++) if (!dust[i].on) slot = i;
        if (n > 0 && slot >= 0) {
            pick = (int)(rb->rand() % n);
            for (int r = 0; r < MAXR; r++)
                for (int c = 0; c < COLS; c++)
                    if (alive[r][c] && purple(r, c) && pick-- == 0) {
                        dust[slot].on = true; dust[slot].x = ffx(c) + 2; dust[slot].y = ffy(r, c) + FH;
                    }
        }
    }
    for (int i = 0; i < MAXDUST; i++) {
        if (!dust[i].on) continue;
        dust[i].y += level > 3 ? 3 : 2;
        int bot = dust[i].y + 5;
        for (int b = 0; b < NBUSH && dust[i].on; b++) {
            int c = (dust[i].x + 2 - bush_x[b]) / 2, r = (bot - BUSH_Y) / 2;
            if (dust[i].x + 2 >= bush_x[b] && c < BW && bot >= BUSH_Y && r < BH && bush[b][r][c]) {
                erode(b, r, c); erode(b, r + 1, c); dust[i].on = false;
            }
        }
        if (dust[i].on && bot >= PY && dust[i].y <= PY + PW && dust[i].x + 4 >= px && dust[i].x <= px + PW) {
            nap = 25; dust[i].on = false; beam_y = -1;
        }
        if (dust[i].y >= BOT_Y) dust[i].on = false;
    }
    for (int i = 0; i < 6; i++) if (pops[i].t > 0) pops[i].t--;
    /* swarm wears the hedgerows */
    if (left_cnt > 0 && swy + lowest * 12 + FH + 2 >= BUSH_Y)
        for (int r = 0; r < MAXR; r++)
            for (int c = 0; c < COLS; c++) {
                if (!alive[r][c]) continue;
                int y = ffy(r, c), x = ffx(c);
                if (y + FH < BUSH_Y) continue;
                for (int b = 0; b < NBUSH; b++)
                    for (int br = 0; br < BH; br++)
                        for (int bc = 0; bc < BW; bc++) {
                            int bx = bush_x[b] + bc * 2, by = BUSH_Y + br * 2;
                            if (bx + 2 > x && bx < x + FW && by + 2 > y && by < y + FH) bush[b][br][bc] = 0;
                        }
            }
    if (left_cnt <= 0) return 2;
    if (swy + lowest * 12 + FH >= PY) return 1;
    return 0;
}

/* ---------- drawing ---------- */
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

static void draw_jar(int x, int y, int fill)   /* 8 wide, 7 tall */
{
    fwf_rect(x + 1, y, 6, 1, C_GREY);
    fwf_rect(x, y + 1, 1, 6, C_SKY); fwf_rect(x + 7, y + 1, 1, 6, C_SKY);
    fwf_rect(x, y + 6, 8, 1, C_SKY);
    if (fill > 0) fwf_rect(x + 1, y + 6 - fill, 6, fill, rgb(0xfff2a0));
}

static void draw_scene(bool show_pet)
{
    fwf_rect(0, TOPY, LCD_WIDTH, BOT_Y - TOPY, rgb(0x141a42));
    for (int i = 0; i < 16; i++)
        fwf_px((i * 47 + 11) % LCD_WIDTH, TOPY + 4 + (i * 29) % 90, ((frame_no >> 3) + i) & 3 ? C_GREY : C_CREAM);
    fwf_rect(0, PY + PW - 2, LCD_WIDTH, BOT_Y - PY - PW + 2, C_DGREEN);
    for (int x = 0; x < LCD_WIDTH; x += 6) fwf_rect(x, PY + PW - 3, 2, 3, C_DGREEN);
    for (int b = 0; b < NBUSH; b++)
        for (int r = 0; r < BH; r++)
            for (int c = 0; c < BW; c++)
                if (bush[b][r][c])
                    fwf_rect(bush_x[b] + c * 2, BUSH_Y + r * 2, 2, 2,
                             r == 0 ? rgb(0x62b873) : ((c + r) & 1) ? C_GREEN : C_DGREEN);
    for (int r = 0; r < MAXR; r++)
        for (int c = 0; c < COLS; c++)
            if (alive[r][c])
                fwf_blit(ffx(c), ffy(r, c), FW, FH, ff_img[purple(r, c)][((frame_no >> 2) + c) & 1], false);
    if (moth_on) {
        int my = 14 + bobtab[(frame_no >> 1) & 7];
        fwf_rrect(moth_x - 2, my - 2, 15, 10, 2, rgb(0x3a3a6a));
        fwf_blit(moth_x, my, 11, 6, moth_img[(frame_no >> 2) & 1], false);
    }
    for (int i = 0; i < MAXDUST; i++)
        if (dust[i].on) {
            fwf_rrect(dust[i].x, dust[i].y, 5, 5, 2, rgb(0xb48ce0));
            fwf_px(dust[i].x + 2, dust[i].y + 2, C_WHITE);
        }
    if (beam_y >= 0) {
        for (int y = beam_y; y < PY - 6; y += 2) {
            fwf_px(beam_x, y, C_WHITE); fwf_px(beam_x, y + 1, rgb(0xfff2a0));
            if (!((y >> 1) & 1)) { fwf_px(beam_x - 1, y, C_GOLD); fwf_px(beam_x + 1, y + 1, C_GOLD); }
        }
        fwf_rrect(beam_x - 2, beam_y, 5, 6, 2, rgb(0xfff2a0));
    }
    if (show_pet) {
        int fill = total_cnt ? (caught * 5) / total_cnt : 0;
        fwf_blit(px, PY, PW, PW, pet14, false);
        draw_jar(px + 3, PY - 7, fill);
        if (nap > 0) {
            fwf_text(px + PW - 4, PY - 12 - ((frame_no >> 2) & 1), "z", C_CREAM);
            fwf_text(px + PW + 2, PY - 18 - ((frame_no >> 2) & 1), "Z", C_WHITE);
        }
    }
    for (int i = 0; i < 6; i++)
        if (pops[i].t > 0) {
            int t = 14 - pops[i].t, cx = pops[i].x + 4, cy = pops[i].y + 4;
            fb_data g = t < 8 ? C_WHITE : C_GOLD;
            fwf_px(cx - t, cy, g); fwf_px(cx + t, cy, g); fwf_px(cx, cy - t, g); fwf_px(cx, cy + t, g);
            fwf_px(cx - t / 2, cy - t / 2, g); fwf_px(cx + t / 2, cy - t / 2, g);
            fwf_px(cx - t / 2, cy + t / 2, g); fwf_px(cx + t / 2, cy + t / 2, g);
            if (pops[i].v >= 100 || t > 4) {
                char b[8];
                rb->snprintf(b, sizeof(b), "%d", pops[i].v);
                fwf_text(pops[i].x, pops[i].y - t, b, C_CREAM);
            }
        }
    draw_hud();
}

static const char *const help_lines[] = {
    "LEFT/RIGHT: move.", "UP: jar-beam to", "catch fireflies.", "Purple ones drop",
    "dust: dodge or nap.", "Bushes give cover", "but wear away.", "Catch the moth!",
    "Keep them off grass", "SELECT = pause." };
#define HELP_N 10

static void title_screen(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, rgb(0x141a42));
    for (int i = 0; i < 30; i++)
        fwf_px((i * 53 + 7) % LCD_WIDTH, (i * 31 + 3) % 150, i & 1 ? C_CREAM : C_GREY);
    for (int x = 0; x < LCD_WIDTH; x += 8) {
        fwf_rect(x, LCD_HEIGHT - 14, 8, 14, C_GREEN);
        fwf_rect(x, LCD_HEIGHT - 14, 8, 2, C_DGREEN);
    }
    fwf_panel(8, 8, LCD_WIDTH - 16, 36, C_CREAM);
    fwf_textc(LCD_WIDTH / 2 + 1, 13, "Firefly", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, "Firefly", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, "Jar", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, "Jar", C_ORANGE);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, 47, b, C_CREAM);
    for (int i = 0; i < 5; i++)
        fwf_blit(14 + i * 20, 58 + (i & 1) * 5, FW, FH, ff_img[i == 2][i & 1], false);
    fwf_blit(57, 72, PW, PW, pet14, false);
    draw_jar(60, 65, 4);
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
