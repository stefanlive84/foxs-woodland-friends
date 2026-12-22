/* Tunnel Trouble: the pet digs tunnels through layered earth collecting roots
 * and carrots. Grumpy moles roam the tunnels; digging under a stone drops it
 * on them, and a stunned mole gets bonked away to a cartoon "zzz".
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"

#define GAME    "tunnel"
#define CLEAR_TXT "Roots all out!"
#define TS      9           /* tile size in pixels */
#define COLS    14
#define ROWS    15
#define UT      12          /* movement units per tile */
#define OX      1
#define OY      12
#define NMOLE   5
#define NSTONE  8

/* '.' soil  ' ' tunnel  r root (needed)  c carrot (bonus)  o stone
 * M mole den (tunnel)  P pet start (row 0 only) */
static const char *const maps[4][ROWS] = {
 { "      P       ", "..............", ".r..........r.", "...o......o...", "..............",
   ".c....r.....c.", "..............", ".r.o......o.r.", "..............", "..............",
   "M    ....    M", "..r..c..c..r..", "..............", ".r..........r.", ".............." },
 { "      P       ", "..............", ".r..........r.", "..............", "...o......o...",
   "..c........c..", "...M......M...", "... ..r... ...", "... ...... ...", "... .r..r. ...",
   ".o. ...... ...", "...        ...", ".r....r....r..", "...c......c...", ".............." },
 { "      P       ", "..............", ".r..o....o..r.", "..............", "..c........c..",
   "....o....o....", ".r............", "......  ......", ".....M  M.....", "......  ......",
   "..r...oo...r..", "..............", ".c..r....r..c.", "..............", ".r..........r." },
 { "      P       ", "..............", ".r....c.....r.", "..o.........o.", "..............",
   "M     ....   M", ".r..c....c..r.", "....o....o....", "..............", "..    M     ..",
   "..............", ".r..c....c..r.", "..o........o..", "..r........r..", ".............." },
};

static const signed char DX[4] = { 0, 1, 0, -1 };
static const signed char DY[4] = { -1, 0, 1, 0 };

static const char *const mole_art[9] = {
    "..kkkkk..", ".kkkkkkk.", "kkwbkwbkk", "kkkkkkkkk", "kkkkppkkk",
    ".kkkppkk.", ".kkkkkkk.", "ccckkkccc", "c.c...c.c" };

enum { MS_NORMAL, MS_STUN, MS_ZZZ, MS_GONE };

struct ent { int tx, ty, dir, p, acc, state, timer, wait; bool moving, slow; };
static struct { int x, y, py, st, t; } stone[NSTONE];

static char grid[ROWS][COLS + 1];
static struct ent pet, mole[NMOLE];
static int nest[NMOLE][2], nnest, nmole, pstart_x, pstart_y;
static int score, lives, level, next_life, frame_no, best_shown, roots, pwant, pwant_t, msp;
static fb_data pet9[81], pet8[64], mole_n[81], mole_s[81];

static inline int iabs(int v) { return v < 0 ? -v : v; }
static void add_score(int n)
{
    score += n;
    if (score >= next_life) { next_life += 2500; if (lives < 5) lives++; }
}

static void build_mole(fb_data *dst, bool stun)
{
    for (int y = 0; y < 9; y++)
        for (int x = 0; x < 9; x++) {
            fb_data v;
            switch (mole_art[y][x]) {
            case 'k': v = rgb(0x8a6a58); break;
            case 'p': v = C_PINK; break;
            case 'c': v = C_CREAM; break;
            case 'w': v = stun ? C_WHITE : C_CREAM; break;
            case 'b': v = stun ? C_GOLD : C_NAVY; break;
            default: v = CLEAR_PX;
            }
            dst[y * 9 + x] = v;
        }
    if (!stun) { dst[1 * 9 + 2] = C_BROWN; dst[1 * 9 + 6] = C_BROWN; dst[0 * 9 + 3] = C_BROWN; dst[0 * 9 + 5] = C_BROWN; }
}

static void init_assets(void)
{
    fwf_pet_scaled(pet9, 9);
    fwf_pet_scaled(pet8, 8);
    build_mole(mole_n, false);
    build_mole(mole_s, true);
}

/* tunnel tile empty (stones and soil are not) */
static inline bool is_open(int x, int y)
{
    return x >= 0 && y >= 0 && x < COLS && y < ROWS && grid[y][x] == ' ';
}

static bool can_enter(int x, int y)
{
    return x >= 0 && y >= 0 && x < COLS && y < ROWS && grid[y][x] != 'o';
}

static void load_level(int lv)
{
    const char *const *m = maps[(lv - 1) & 3];
    nnest = 0; roots = 0;
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            char c = m[y][x];
            if (c == 'P') { pstart_x = x; pstart_y = y; c = ' '; }
            else if (c == 'M') { if (nnest < NMOLE) { nest[nnest][0] = x; nest[nnest][1] = y; nnest++; } c = ' '; }
            else if (c == 'r') roots++;
            grid[y][x] = c;
        }
        grid[y][COLS] = 0;
    }
    nmole = nnest + (lv - 1) / 4;
    if (nmole > NMOLE) nmole = NMOLE;
    msp = lv >= 6 ? 4 : 3;
    for (int i = 0; i < NSTONE; i++) stone[i].st = 0;
}

static int mole_choose(struct ent *c)
{
    int cand[4], n = 0, rev = (c->dir + 2) & 3, best = 0;
    long bd = 0;
    for (int d = 0; d < 4; d++)
        if (d != rev && is_open(c->tx + DX[d], c->ty + DY[d]) && c->ty + DY[d] >= 1) cand[n++] = d;
    if (!n) return (is_open(c->tx + DX[rev], c->ty + DY[rev]) && c->ty + DY[rev] >= 1) ? rev : -1;
    if (n == 1 || (rb->rand() % 10) >= 7) return cand[(int)(rb->rand() % n)];
    for (int i = 0; i < n; i++) {
        int nx = c->tx + DX[cand[i]] - pet.tx, ny = c->ty + DY[cand[i]] - pet.ty;
        long dd = (long)nx * nx + (long)ny * ny;
        if (i == 0 || dd < bd) { bd = dd; best = i; }
    }
    return cand[best];
}

static void mole_spawn(int i, int wait)
{
    struct ent *c = &mole[i];
    int k = i % (nnest ? nnest : 1);
    c->tx = nest[k][0]; c->ty = nest[k][1];
    c->p = 0; c->acc = 0; c->state = MS_NORMAL; c->wait = wait; c->dir = 0;
    c->dir = mole_choose(c);
    c->moving = c->dir >= 0;
    if (c->dir < 0) c->dir = 1;
}

static void reset_actors(void)
{
    pet.tx = pstart_x; pet.ty = pstart_y; pet.dir = 1; pet.p = 0; pet.moving = false; pet.acc = 0;
    pwant = -1; pwant_t = 0;
    for (int i = 0; i < NMOLE; i++) {
        mole_spawn(i, 50 + i * 40);
        if (i >= nmole) mole[i].state = MS_GONE, mole[i].timer = 1 << 30;
    }
}

static void start_move(int d)
{
    int x = pet.tx + DX[d], y = pet.ty + DY[d];
    char c = grid[y][x];
    pet.dir = d; pet.moving = true; pet.slow = false;
    if (c == '.' || c == 'r' || c == 'c') {
        pet.slow = true;
        if (c == 'r') { roots--; add_score(15); }
        else if (c == 'c') add_score(50);
        grid[y][x] = ' ';
    }
}

static int held_dir(void)
{
    int s = rb->button_status();
    return (s & BUTTON_UP) ? 0 : (s & BUTTON_RIGHT) ? 1 : (s & BUTTON_DOWN) ? 2 : (s & BUTTON_LEFT) ? 3 : -1;
}

static void pet_step(void)
{
    int h = held_dir();
    if (fwf_dir >= 0) { pwant = fwf_dir; pwant_t = 6; }
    else if (h >= 0) { pwant = h; pwant_t = 2; }
    else if (pwant_t > 0 && --pwant_t == 0) pwant = -1;
    if (pet.moving && pwant == ((pet.dir + 2) & 3) && pet.p > 0) {
        pet.tx += DX[pet.dir]; pet.ty += DY[pet.dir];
        pet.p = UT - pet.p; pet.dir = pwant; pet.slow = false; pwant = -1;
    }
    if (!pet.moving) {
        if (pwant >= 0 && can_enter(pet.tx + DX[pwant], pet.ty + DY[pwant])) { start_move(pwant); pwant = -1; }
        else return;
    }
    pet.acc += pet.slow ? 3 : 5;
    pet.p += pet.acc >> 1; pet.acc &= 1;
    if (pet.p >= UT) {
        pet.p -= UT;
        pet.tx += DX[pet.dir]; pet.ty += DY[pet.dir];
        if (pwant >= 0 && can_enter(pet.tx + DX[pwant], pet.ty + DY[pwant])) { start_move(pwant); pwant = -1; }
        else { pet.moving = false; pet.p = 0; }
    }
}

static void mole_step(int i)
{
    struct ent *c = &mole[i];
    if (c->state == MS_GONE) { if (i < nmole && --c->timer <= 0) mole_spawn(i, 20); return; }
    if (c->state == MS_ZZZ) { if (--c->timer <= 0) { c->state = MS_GONE; c->timer = 220; } return; }
    if (c->state == MS_STUN) {
        if (--c->timer <= 0) { c->state = MS_NORMAL; c->acc = 0; }
        return;
    }
    if (c->wait > 0) { c->wait--; return; }
    if (!c->moving) {
        c->dir = mole_choose(c);
        if (c->dir < 0) { c->dir = 1; return; }
        c->moving = true;
    }
    c->acc += msp;
    c->p += c->acc >> 1; c->acc &= 1;
    while (c->p >= UT) {
        c->p -= UT;
        c->tx += DX[c->dir]; c->ty += DY[c->dir];
        c->dir = mole_choose(c);
        if (c->dir < 0) { c->dir = 1; c->moving = false; c->p = 0; break; }
    }
}

static void stun_mole(struct ent *c)
{
#ifdef SIM_TRACE
    fprintf(stderr, "stun at frame %d\n", frame_no);
#endif
    c->state = MS_STUN; c->timer = 150; c->wait = 0;
    if (c->p > UT / 2) { c->tx += DX[c->dir]; c->ty += DY[c->dir]; }
    c->p = 0;
}

static bool pet_covers(int x, int y)
{
    if (pet.tx == x && pet.ty == y) return true;
    return pet.moving && pet.tx + DX[pet.dir] == x && pet.ty + DY[pet.dir] == y;
}

static void stones_step(void)
{
    for (int y = 0; y < ROWS - 1; y++)
        for (int x = 0; x < COLS; x++) {
            bool known = false;
            if (grid[y][x] != 'o' || grid[y + 1][x] != ' ' || pet_covers(x, y + 1)) continue;
            for (int i = 0; i < NSTONE; i++) if (stone[i].st && stone[i].x == x && stone[i].y == y) known = true;
            if (known) continue;
            for (int i = 0; i < NSTONE; i++)
                if (!stone[i].st) { stone[i].st = 1; stone[i].x = x; stone[i].y = y; stone[i].t = 14; stone[i].py = 0; break; }
        }
    for (int i = 0; i < NSTONE; i++) {
        if (stone[i].st == 1) {
            if (--stone[i].t > 0) continue;
            if (grid[stone[i].y + 1][stone[i].x] == ' ' && !pet_covers(stone[i].x, stone[i].y + 1)) {
                grid[stone[i].y][stone[i].x] = ' '; stone[i].st = 2; stone[i].py = 0;
            } else stone[i].st = 0;
        }
        if (stone[i].st == 2) {
            bool dead = false;
            stone[i].py += 3;
            if (stone[i].py >= TS) {
                stone[i].py -= TS; stone[i].y++;
                if (stone[i].y + 1 >= ROWS || grid[stone[i].y + 1][stone[i].x] != ' ') {
                    grid[stone[i].y][stone[i].x] = 'o'; stone[i].st = 0;
                }
            }
            for (int m = 0; m < NMOLE && stone[i].st == 2; m++) {
                struct ent *c = &mole[m];
                int sx = stone[i].x * UT, sy = stone[i].y * UT + stone[i].py * UT / TS;
                int mx = c->tx * UT + DX[c->dir] * c->p, my = c->ty * UT + DY[c->dir] * c->p;
                if (c->state == MS_NORMAL && iabs(mx - sx) < 9 && iabs(my - sy) < 9) {
                    stun_mole(c); add_score(100); dead = true;
                }
            }
            if (dead) stone[i].st = 0;
        }
    }
}

/* 0 fine, 1 pet caught by a mole */
static int collide(void)
{
    int px = pet.tx * UT + DX[pet.dir] * pet.p, py = pet.ty * UT + DY[pet.dir] * pet.p, hit = 0;
    for (int i = 0; i < NMOLE; i++) {
        struct ent *c = &mole[i];
        int cx = c->tx * UT + DX[c->dir] * c->p, cy = c->ty * UT + DY[c->dir] * c->p;
        if (c->state == MS_GONE || c->state == MS_ZZZ) continue;
        if (iabs(cx - px) < 9 && iabs(cy - py) < 9) {
            if (c->state == MS_STUN) {
#ifdef SIM_TRACE
                fprintf(stderr, "bonk at frame %d\n", frame_no);
#endif
                c->state = MS_ZZZ; c->timer = 30; add_score(200); }
            else hit = 1;
        }
    }
    return hit;
}

static int step(void)
{
    pet_step();
    for (int i = 0; i < NMOLE; i++) mole_step(i);
    stones_step();
#ifdef SIM_TRACE
    if (frame_no % 10 == 0) { fprintf(stderr, "f%d pet %d,%d moles", frame_no, pet.tx, pet.ty); for (int i = 0; i < NMOLE; i++) fprintf(stderr, " [%d,%d s%d]", mole[i].tx, mole[i].ty, mole[i].state); for (int i = 0; i < NSTONE; i++) if (stone[i].st) fprintf(stderr, " stone%d(%d,%d)", stone[i].st, stone[i].x, stone[i].y); fprintf(stderr, "\n"); }
#endif
    if (roots <= 0) return 2;
    return collide();
}

/* ---------- drawing ---------- */
static fb_data soil_col(int y)
{
    return y < 4 ? rgb(0xc09462) : y < 7 ? rgb(0xa67040) : y < 10 ? rgb(0x8a5430) : y < 13 ? rgb(0x703f26) : rgb(0x5c3220);
}

static void draw_tile(int x, int y)
{
    int px = OX + x * TS, py = OY + y * TS;
    char c = grid[y][x];
    if (y == 0) {
        fwf_rect(px, py, TS, TS, C_SKY);
        fwf_rect(px, py + TS - 3, TS, 3, C_GREEN);
        fwf_rect(px, py + TS - 3, TS, 1, C_DGREEN);
        return;
    }
    if (c == ' ') {
        fwf_rect(px, py, TS, TS, rgb(0x2a1a12));
        if (y > 1 && grid[y - 1][x] != ' ') fwf_rect(px, py, TS, 1, soil_col(y));
        return;
    }
    fwf_rect(px, py, TS, TS, soil_col(y));
    for (int j = 0; j < TS; j++)
        for (int i = 0; i < TS; i++)
            if (((i * 5 + j * 7 + x * 3 + y) % 11) == 0) fwf_px(px + i, py + j, soil_col(y + 3));
    if (c == 'r') {
        fwf_rrect(px + 2, py + 3, 5, 5, 2, C_CREAM);
        fwf_rect(px + 4, py + 6, 1, 3, C_SAND);
        fwf_rect(px + 3, py + 1, 1, 3, C_GREEN); fwf_rect(px + 5, py + 1, 1, 3, C_GREEN);
    } else if (c == 'c') {
        fwf_rect(px + 2, py + 3, 5, 2, C_ORANGE);
        fwf_rect(px + 3, py + 5, 3, 2, C_ORANGE);
        fwf_px(px + 4, py + 7, C_ORANGE);
        fwf_rect(px + 3, py + 1, 1, 2, C_GREEN); fwf_rect(px + 5, py + 1, 1, 2, C_GREEN); fwf_px(px + 4, py, C_GREEN);
    }
}

static void draw_stone(int x, int y, int off)
{
    int px = OX + x * TS + off, py = OY + y * TS;
    fwf_rrect(px + 1, py + 1, TS - 2, TS - 2, 2, C_GREY);
    fwf_rect(px + 2, py + 2, 3, 1, C_CREAM);
    fwf_rect(px + 2, py + TS - 3, TS - 4, 1, C_BROWN);
}

static void draw_mole(struct ent *c)
{
    int ux = c->tx * UT + DX[c->dir] * c->p, uy = c->ty * UT + DY[c->dir] * c->p;
    int x = OX + ux * TS / UT, y = OY + uy * TS / UT;
    if (c->state == MS_GONE) return;
    if (c->state == MS_ZZZ) {
        int t = 30 - c->timer;
        fwf_blit(x, y - t / 2, 9, 9, mole_s, (t >> 1) & 1);
        fwf_text(x + 2, y - 8 - t / 2, "zzz", C_WHITE);
        return;
    }
    fwf_blit(x, y, 9, 9, c->state == MS_STUN ? mole_s : mole_n, c->dir == 3);
    if (c->state == MS_STUN) {
        int a = (frame_no >> 1) & 3;
        static const signed char sx[4] = { -3, 0, 3, 0 }, sy[4] = { 0, -2, 0, 2 };
        fwf_px(x + 4 + sx[a], y - 2 + sy[a], C_GOLD);
        fwf_px(x + 4 + sx[(a + 2) & 3], y - 2 + sy[(a + 2) & 3], C_WHITE);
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
    fwf_rect(0, OY + ROWS * TS, LCD_WIDTH, LCD_HEIGHT - OY - ROWS * TS, C_NAVY);
    rb->snprintf(b, sizeof(b), "Roots %d   Best %d", roots, best_shown);
    fwf_textc(LCD_WIDTH / 2, OY + ROWS * TS + 2, b, C_SAND);
}

static void draw_scene(bool show_pet)
{
    fwf_rect(0, OY, LCD_WIDTH, ROWS * TS, C_NAVY);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            if (grid[y][x] == 'o') {
                bool wob = false;
                draw_tile(x, y);
                for (int i = 0; i < NSTONE; i++) if (stone[i].st == 1 && stone[i].x == x && stone[i].y == y) wob = true;
                draw_stone(x, y, wob ? ((frame_no >> 1) & 1) * 2 - 1 : 0);
            } else
                draw_tile(x, y);
        }
    for (int i = 0; i < NSTONE; i++)
        if (stone[i].st == 2) {
            int px = OX + stone[i].x * TS, py = OY + stone[i].y * TS + stone[i].py;
            fwf_rrect(px + 1, py + 1, TS - 2, TS - 2, 2, C_GREY);
            fwf_rect(px + 2, py + 2, 3, 1, C_CREAM);
            fwf_rect(px + 2, py + TS - 3, TS - 4, 1, C_BROWN);
        }
    for (int i = 0; i < NMOLE; i++) draw_mole(&mole[i]);
    if (show_pet) {
        int ux = pet.tx * UT + DX[pet.dir] * pet.p, uy = pet.ty * UT + DY[pet.dir] * pet.p;
        fwf_blit(OX + ux * TS / UT, OY + uy * TS / UT, 9, 9, pet9, pet.dir == 3);
    }
    draw_hud();
}

static const char *const help_lines[] = {
    "D-pad digs tunnels.", "Pull out all roots", "to clear the level;", "carrots are bonus.",
    "Moles bump you:", "that costs a life.", "Dig under a stone", "so it drops on them,",
    "then bonk the dazed", "mole. SELECT=pause." };
#define HELP_N 10

static void title_screen(void)
{
    char b[24];
    for (int y = 0; y < LCD_HEIGHT; y += 8)
        fwf_rect(0, y, LCD_WIDTH, 8, y < 56 ? C_SKY : soil_col(y / 9 - 3));
    fwf_rect(0, 52, LCD_WIDTH, 4, C_GREEN);
    fwf_rect(0, 52, LCD_WIDTH, 1, C_DGREEN);
    fwf_rect(10, 66, 108, 9, rgb(0x2a1a12));
    fwf_panel(8, 8, LCD_WIDTH - 16, 36, C_CREAM);
    fwf_textc(LCD_WIDTH / 2 + 1, 13, "Tunnel", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, "Tunnel", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, "Trouble", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, "Trouble", C_ORANGE);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, 46, b, C_NAVY);
    fwf_blit(44, 66, 9, 9, pet9, false);
    fwf_blit(88, 66, 9, 9, mole_s, true);
    fwf_blit(20, 66, 9, 9, mole_n, false);
    for (int i = 0; i < 3; i++) fwf_rrect(60 + i * 9, 67, 5, 5, 2, i == 1 ? C_ORANGE : C_CREAM);
    fwf_text(95, 58, "zz", C_WHITE);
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
