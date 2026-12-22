/* Berry Burrow: the pet runs a hedge maze eating berries while grumpy crows
 * chase. Golden acorns make the crows flee so they can be bonked.
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"

#define TS      10          /* tile size in pixels */
#define COLS    12
#define ROWS    14
#define UT      24          /* movement units per tile */
#define OX      4
#define OY      12
#define NCROW   4
#define GAME    "burrow"
#define PSPEED  5           /* pet units per frame */

/* Left halves of the four hedge mazes (mirrored at load).
 * # hedge, . berry, o golden acorn, space empty, P pet start, C crow nest */
static const char *const maps[4][ROWS] = {
 { "######", "#o....", "#.##.#", "#.#...", "#.#.##", "#....C", "##.##.", "#.....",
   "#.##.#", "#.#...", "#...#.", "##.#.P", "#o....", "######" },
 { "######", "#o...#", "#.##..", "#.#.#.", "#...#.", "##.#..", "#...#C", "#.#...",
   "#.#.#.", "#...#.", "#.##..", "#.#..P", "#o.#..", "######" },
 { "######", "#o.#..", "#..#.#", "##...#", "#..#..", "#.##.#", "#....C", "#.##.#",
   "#..#..", "##...#", "#..#.#", "#o...P", "#.##..", "######" },
 { "######", "#o....", "#.####", "#.....", "#.####", "#.#...", "#...#C", "#.#.#.",
   "#.#...", "#.#.##", "#.....", "#.##.P", "#o....", "######" },
};

static const signed char DX[4] = { 0, 1, 0, -1 };
static const signed char DY[4] = { -1, 0, 1, 0 };

static const char *const crow_art[10] = {
    "..kkkkkk..", ".kkkkkkkk.", ".kwwkkwwk.", ".kxwkkxwk.", ".kkkyykkk.",
    "kkkkyykkkk", "klkkkkkklk", ".kkkkkkkk.", "..kkkkkk..", "..y....y.." };

enum { CS_NORMAL, CS_SCARED, CS_GONE };

struct ent {
    int tx, ty, dir, p, acc, state, timer, wait;
    bool moving;
};

static char grid[ROWS][COLS + 1];
static struct ent pet, crow[NCROW];
static int nest[2][2], pstart_x, pstart_y;
static int score, lives, level, berries, pwant, pwant_t, scare, chain, frame_no, next_life;
static int ncrow, crow_s2;
static int best_shown;
static inline int iabs(int v) { return v < 0 ? -v : v; }
static fb_data pet10[100], pet8[64], fox_big[1024];
static fb_data crow_n[100], crow_s[100], crow_w[100];

static bool openc(int x, int y)
{
    return x >= 0 && y >= 0 && x < COLS && y < ROWS && grid[y][x] != '#';
}

static void load_level(int lv)
{
    const char *const *m = maps[(lv - 1) & 3];
    int nn = 0;
    bool havep = false;
    berries = 0;
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS / 2; x++) {
            grid[y][x] = m[y][x];
            grid[y][COLS - 1 - x] = m[y][x];
        }
        grid[y][COLS] = 0;
    }
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            char c = grid[y][x];
            if (c == 'P') {
                if (!havep) { pstart_x = x; pstart_y = y; havep = true; }
                grid[y][x] = ' ';
            } else if (c == 'C') {
                if (nn < 2) { nest[nn][0] = x; nest[nn][1] = y; nn++; }
                grid[y][x] = ' ';
            } else if (c == '.' || c == 'o')
                berries++;
        }
}

static int crow_choose(struct ent *c, int idx)
{
    int cand[4], n = 0, rev = (c->dir + 2) & 3, best = 0;
    long bd = 0;
    bool calm = (frame_no % 700) > 600;
    static const int cx[4] = { 10, 1, 10, 1 }, cy[4] = { 1, 1, 12, 12 };
    int tx = pet.tx, ty = pet.ty;
    for (int d = 0; d < 4; d++)
        if (d != rev && openc(c->tx + DX[d], c->ty + DY[d])) cand[n++] = d;
    if (!n) return rev;
    if (n == 1) return cand[0];
    if (c->state == CS_SCARED) {
        for (int i = 0; i < n; i++) {
            int nx = c->tx + DX[cand[i]] - tx, ny = c->ty + DY[cand[i]] - ty;
            long dd = (long)nx * nx + (long)ny * ny + (rb->rand() & 3);
            if (i == 0 || dd > bd) { bd = dd; best = i; }
        }
        return cand[best];
    }
    if (idx == 2 && !calm)                      /* Moss wanders */
        return cand[rb->rand() % n];
    if (calm || (idx == 3 && iabs(c->tx - tx) + iabs(c->ty - ty) <= 6)) {
        tx = cx[idx]; ty = cy[idx];             /* corners: breather / shy Dusk */
    } else if (idx == 1) {                      /* Pip lies in ambush ahead */
        tx += 4 * DX[pet.dir]; ty += 4 * DY[pet.dir];
    }
    for (int i = 0; i < n; i++) {
        int nx = c->tx + DX[cand[i]] - tx, ny = c->ty + DY[cand[i]] - ty;
        long dd = (long)nx * nx + (long)ny * ny;
        if (i == 0 || dd < bd) { bd = dd; best = i; }
    }
    return cand[best];
}

static void crow_spawn(int i, int wait)
{
    struct ent *c = &crow[i];
    c->tx = nest[i & 1][0]; c->ty = nest[i & 1][1];
    c->p = 0; c->acc = 0; c->state = CS_NORMAL; c->wait = wait; c->dir = 0;
    c->dir = crow_choose(c, i);
    c->moving = true;
}

static void reset_actors(void)
{
    int gap = 40 - 4 * (level > 5 ? 5 : level);
    pet.tx = pstart_x; pet.ty = pstart_y; pet.dir = 1; pet.p = 0; pet.moving = false;
    pwant = -1; pwant_t = 0; scare = 0; chain = 0;
    crow_s2 = 6 + level; if (crow_s2 > 10) crow_s2 = 10;
    ncrow = level < 2 ? 3 : 4;
    for (int i = 0; i < NCROW; i++) {
        crow_spawn(i, 30 + i * gap);
        if (i >= ncrow) crow[i].state = CS_GONE, crow[i].timer = 100000;
    }
}

static void scare_crows(void)
{
    int secs = 8 - level / 2;
    if (secs < 3) secs = 3;
    scare = secs * 25;
    chain = 0;
    for (int i = 0; i < ncrow; i++)
        if (crow[i].state == CS_NORMAL) {
            struct ent *c = &crow[i];
            crow[i].state = CS_SCARED;
            if (c->wait == 0 && c->p > 0) {     /* turn round mid-tile */
                c->tx += DX[c->dir]; c->ty += DY[c->dir];
                c->p = UT - c->p; c->dir = (c->dir + 2) & 3;
            }
        }
}

static void eat(void)
{
    char c = grid[pet.ty][pet.tx];
    if (c == '.') { score += 10; berries--; grid[pet.ty][pet.tx] = ' '; }
    else if (c == 'o') { score += 50; berries--; grid[pet.ty][pet.tx] = ' '; scare_crows(); }
    else return;
    if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
}

static void pet_step(void)
{
    if (fwf_dir >= 0) { pwant = fwf_dir; pwant_t = 25; }
    else if (pwant_t > 0 && --pwant_t == 0) pwant = -1;
    if (pet.moving && pwant == ((pet.dir + 2) & 3) && pet.p > 0) {
        pet.tx += DX[pet.dir]; pet.ty += DY[pet.dir];
        pet.p = UT - pet.p; pet.dir = pwant; pwant = -1;
    }
    if (!pet.moving) {
        if (pwant >= 0 && openc(pet.tx + DX[pwant], pet.ty + DY[pwant])) {
            pet.dir = pwant; pet.moving = true; pwant = -1;
        } else return;
    }
    pet.p += PSPEED;
    while (pet.p >= UT) {
        pet.p -= UT;
        pet.tx += DX[pet.dir]; pet.ty += DY[pet.dir];
        eat();
        if (pwant >= 0 && openc(pet.tx + DX[pwant], pet.ty + DY[pwant])) {
            pet.dir = pwant; pwant = -1;
        } else if (!openc(pet.tx + DX[pet.dir], pet.ty + DY[pet.dir])) {
            pet.moving = false; pet.p = 0; break;
        }
    }
}

static void crow_step(int i)
{
    struct ent *c = &crow[i];
    if (c->state == CS_GONE) {
        if (i < ncrow && --c->timer <= 0) crow_spawn(i, 15);
        return;
    }
    if (c->wait > 0) { c->wait--; return; }
    c->acc += c->state == CS_SCARED ? 4 : crow_s2;
    c->p += c->acc >> 1;
    c->acc &= 1;
    while (c->p >= UT) {
        c->p -= UT;
        c->tx += DX[c->dir]; c->ty += DY[c->dir];
        c->dir = crow_choose(c, i);
    }
}

/* 1 = pet caught, 0 = fine */
static int collide(void)
{
    int px = pet.tx * UT + DX[pet.dir] * pet.p, py = pet.ty * UT + DY[pet.dir] * pet.p;
    for (int i = 0; i < ncrow; i++) {
        struct ent *c = &crow[i];
        if (c->state == CS_GONE) continue;
        int cx = c->tx * UT + DX[c->dir] * c->p, cy = c->ty * UT + DY[c->dir] * c->p;
        if (iabs(cx - px) < 14 && iabs(cy - py) < 14) {
            if (c->state == CS_SCARED) {
                score += 200 << (chain > 3 ? 3 : chain);
                chain++;
                c->state = CS_GONE; c->timer = 75;
                if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
            } else
                return 1;
        }
    }
    return 0;
}

/* ---------- drawing ---------- */
static void build_crow(fb_data *dst, fb_data body, fb_data hi, fb_data beak, fb_data eye)
{
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 10; x++) {
            fb_data v;
            switch (crow_art[y][x]) {
            case 'k': v = body; break;
            case 'l': v = hi; break;
            case 'y': v = beak; break;
            case 'w': v = eye; break;
            case 'x': v = C_BROWN; break;
            default: v = CLEAR_PX;
            }
            dst[y * 10 + x] = v;
        }
}

static void draw_wall(int x, int y)
{
    int px = OX + x * TS, py = OY + y * TS;
    fwf_rect(px, py, TS, TS, C_GREEN);
    for (int j = 0; j < TS; j++)
        for (int i = 0; i < TS; i++)
            if (((i * 3 + j * 5 + x + y) % 9) == 0) fwf_px(px + i, py + j, C_DGREEN);
    if (y > 0 && grid[y - 1][x] != '#') fwf_rect(px, py, TS, 1, C_DGREEN);
    if (y < ROWS - 1 && grid[y + 1][x] != '#') fwf_rect(px, py + TS - 1, TS, 1, C_DGREEN);
    if (x > 0 && grid[y][x - 1] != '#') fwf_rect(px, py, 1, TS, C_DGREEN);
    if (x < COLS - 1 && grid[y][x + 1] != '#') fwf_rect(px + TS - 1, py, 1, TS, C_DGREEN);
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
    fwf_rect(0, OY + ROWS * TS, LCD_WIDTH, LCD_HEIGHT - OY - ROWS * TS, C_NAVY);
    if (scare > 0) {
        fwf_rrect(4, OY + ROWS * TS + 2, 120, 5, 2, C_GREY);
        fwf_rrect(4, OY + ROWS * TS + 2, 120 * scare / 200 + 2, 5, 2, C_GOLD);
    } else {
        rb->snprintf(b, sizeof(b), "Best %d", best_shown);
        fwf_textc(LCD_WIDTH / 2, OY + ROWS * TS + 1, b, C_SAND);
    }
}

static void draw_scene(bool show_pet)
{
    fwf_rect(0, OY, LCD_WIDTH, ROWS * TS, C_NAVY);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int px = OX + x * TS, py = OY + y * TS;
            char c = grid[y][x];
            if (c == '#') { draw_wall(x, y); continue; }
            fwf_rect(px, py, TS, TS, C_CREAM);
            if (c == '.') {
                fwf_rect(px + 3, py + 4, 4, 3, C_RED);
                fwf_rect(px + 4, py + 3, 2, 5, C_RED);
                fwf_px(px + 4, py + 4, C_PINK);
            } else if (c == 'o') {
                fwf_rrect(px + 2, py + 3, 6, 6, 2, C_GOLD);
                fwf_rect(px + 2, py + 2, 6, 2, C_BROWN);
                fwf_px(px + 4, py + 5, C_WHITE);
                if ((frame_no >> 2) & 1) fwf_px(px + 8, py + 1, C_ORANGE);
            }
        }
    for (int i = 0; i < NCROW; i++) {
        struct ent *c = &crow[i];
        if (c->state == CS_GONE) continue;
        int ux = c->tx * UT + DX[c->dir] * c->p, uy = c->ty * UT + DY[c->dir] * c->p;
        const fb_data *img = crow_n;
        if (c->state == CS_SCARED) img = (scare < 40 && ((frame_no >> 2) & 1)) ? crow_w : crow_s;
        fwf_blit(OX + ux * TS / UT, OY + uy * TS / UT, 10, 10, img, c->dir == 3);
    }
    if (show_pet) {
        int ux = pet.tx * UT + DX[pet.dir] * pet.p, uy = pet.ty * UT + DY[pet.dir] * pet.p;
        int bob = (pet.moving && ((frame_no >> 1) & 1)) ? 1 : 0;
        fwf_blit(OX + ux * TS / UT, OY + uy * TS / UT - bob, 10, 10, pet10, pet.dir == 3);
    }
    draw_hud();
}

static void banner(const char *a, const char *b)
{
    fwf_panel(14, 66, LCD_WIDTH - 28, b ? 34 : 22, C_CREAM);
    fwf_textc(LCD_WIDTH / 2, 72, a, C_ORANGE);
    if (b) fwf_textc(LCD_WIDTH / 2, 72 + font_h + 4, b, C_BROWN);
}

static const char *const help_lines[] = {
    "Eat every berry!", "D-pad turns the fox;", "it keeps running.", "Crows chase you:",
    "a touch costs a life.", "Gold acorns scare", "crows - bonk them!", "SELECT = pause." };

static void wait_frames(int n)
{
    long dl = *rb->current_tick + FRAME;
    while (n-- > 0 && !fwf_usb) fwf_pump(&dl);
}

/* returns 0 normal end, FWF_USB */
static int play(void)
{
    long dl;
    int r;
    score = 0; lives = 3; level = 1; next_life = 2500;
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
            bool caught;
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
                    fwf_help("How to play", help_lines, 8);
                    if (fwf_usb) return FWF_USB;
                }
                if (r == 2) { (best_shown = fwf_finish(GAME, score)); return 0; }
                dl = *rb->current_tick + FRAME;
                continue;
            }
            frame_no++;
            pet_step();
            for (int i = 0; i < NCROW; i++) crow_step(i);
            if (scare > 0 && --scare == 0)
                for (int i = 0; i < ncrow; i++)
                    if (crow[i].state == CS_SCARED) crow[i].state = CS_NORMAL;
            caught = collide() != 0;
            if (berries <= 0) {
                char b[24];
                score += 100 * level;
                (best_shown = fwf_finish(GAME, score));
                draw_scene(true);
                rb->snprintf(b, sizeof(b), "Score %d", score);
                banner("Burrow clear!", b);
                rb->lcd_update();
                wait_frames(60);
                level++;
                break;
            }
            if (caught) {
                for (int k = 0; k < 28 && !fwf_usb; k++) {
                    draw_scene((k >> 1) & 1);
                    rb->lcd_update();
                    fwf_pump(&dl);
                }
                if (fwf_usb) return FWF_USB;
                if (--lives < 0) {
                    char b[24];
                    int best;
                    lives = 0;
                    best = fwf_finish(GAME, score); best_shown = best;
                    draw_scene(false);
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
    fwf_textc(LCD_WIDTH / 2 + 1, 13, "Berry", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, "Berry", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, "Burrow", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, "Burrow", C_ORANGE);
    fwf_blit(48, 50, 32, 32, fox_big, false);
    fwf_rrect(12, 58, 14, 14, 2, C_CREAM);
    fwf_rrect(102, 58, 14, 14, 2, C_CREAM);
    fwf_blit(14, 60, 10, 10, crow_n, false);
    fwf_blit(104, 60, 10, 10, crow_n, true);
    for (int i = 0; i < 4; i++) {
        fwf_rect(30 + i * 5, 68, 3, 3, C_RED);
        fwf_rect(80 + i * 5, 68, 3, 3, C_RED);
    }
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, 86, b, C_CREAM);
}

enum plugin_status plugin_start(const void *param)
{
    fwf_level_ptr = &level;
    static const char *const items[] = { "Play", "How to play", "Quit" };
    int r, played = 0;
    (void)param;
    fwf_init();
    fwf_load_pet();
    best_shown = fwf_best(GAME);
    for (int i = 0; i < 1024; i++) fox_big[i] = pet32[i];
    fwf_pet_scaled(pet10, 10);
    fwf_pet_scaled(pet8, 8);
    build_crow(crow_n, C_NAVY, rgb(0x5a62a8), C_ORANGE, C_WHITE);
    build_crow(crow_s, rgb(0x6fa8dc), C_SKY, C_WHITE, C_WHITE);
    build_crow(crow_w, C_WHITE, C_SKY, C_ORANGE, C_NAVY);
    for (;;) {
        title_screen();
        r = fwf_menu("Menu", items, 3, 118);
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        if (r == 1) {
            title_screen();
            fwf_help("How to play", help_lines, 8);
            if (fwf_usb) return PLUGIN_USB_CONNECTED;
            continue;
        }
        if (r == 2) break;
        r = play();
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        played = 1;
        break;
    }
    if (!played) fwf_finish(GAME, 0);
    return PLUGIN_OK;
}
