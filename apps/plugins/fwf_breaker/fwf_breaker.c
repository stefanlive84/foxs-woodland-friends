/* Leaf Breaker: a log paddle bounces a pinecone into bark, leaf and mushroom
 * blocks; power-ups drop. Original game, GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"

#define GAME   "breaker"
#define BCOLS  8
#define BROWS  8
#define BW     16
#define BH     8
#define BY0    16               /* top of the block field */
#define TOP    12               /* ceiling (below the HUD) */
#define PADY   144
#define PADH   6
#define GROUND 152              /* ball lost below this */
#define BS     5                /* ball size */
#define NBALL  3
#define NPW    4
#define NLAYOUT 6

enum { K_NONE, K_LEAF, K_BARK, K_MUSH, K_ROOT };
enum { P_WIDE, P_TRIPLE, P_SLOW, P_STICKY };

/* '.' empty, l leaf, b bark (2 hits), m mushroom (drops power-up), R root (unbreakable) */
static const char *const layouts[NLAYOUT][BROWS] = {
 { "........", "..llll..", ".llmmll.", "llllllll", ".bbbbbb.", "..bbbb..", "........", "........" },
 { "m.l..l.m", "bllllllb", "l.m..m.l", "lllbblll", "l.m..m.l", "bllllllb", "........", "........" },
 { "llllllll", "R.bbbb.R", "R.llll.R", "R.mmmm.R", "R.llll.R", "bbbbbbbb", "........", "........" },
 { "lblblblb", "blblblbl", "lmlmlmlm", "blblblbl", "lblblblb", "........", "........", "........" },
 { "...bb...", "..bbbb..", ".bllllb.", ".llmmll.", ".llllll.", "..llll..", "...bb...", "........" },
 { "lllll..R", "R..lllll", "lllll..R", "bbbbb..R", "R..mmmmm", "bbbbbbbb", "........", "........" },
};

/* launch directions for paddle hit zones 0..8: sin, cos (x256) from -60 to +60 degrees */
static const short ang_s[9] = { -222, -181, -128, -66, 0, 66, 128, 181, 222 };
static const short ang_c[9] = { 128, 181, 222, 247, 256, 247, 222, 181, 128 };

struct block { unsigned char kind, hp; };
struct ball { int x, y, ux, uy; bool on, stuck; int off; };      /* x,y in 1/256 px */
struct pwr { int x, y, type; bool on; };

static struct block blk[BROWS][BCOLS];
static struct ball balls[NBALL];
static struct pwr pws[NPW];
static int score, lives, level, left_blocks, padx, padw, wide_t, slow_t, sticky_t, frame_no;
static int best_shown;
static fb_data fox10[100], fox8[64], fox_big[1024];
static fb_data C_BARK, C_BARK2, C_ROOT, C_LEAF2;

static void load_layout(int lv)
{
    const char *const *m = layouts[(lv - 1) % NLAYOUT];
    left_blocks = 0;
    for (int r = 0; r < BROWS; r++)
        for (int c = 0; c < BCOLS; c++) {
            struct block *b = &blk[r][c];
            switch (m[r][c]) {
            case 'l': b->kind = K_LEAF; b->hp = 1; break;
            case 'b': b->kind = K_BARK; b->hp = 2; break;
            case 'm': b->kind = K_MUSH; b->hp = 1; break;
            case 'R': b->kind = K_ROOT; b->hp = 9; break;
            default:  b->kind = K_NONE; b->hp = 0;
            }
            if (b->kind != K_NONE && b->kind != K_ROOT) left_blocks++;
        }
}

static int base_speed(void)
{
    int s = 470 + 26 * level;
    if (s > 800) s = 800;
    return slow_t > 0 ? s * 6 / 10 : s;
}

static void ball_to_paddle(struct ball *b, int off)
{
    b->on = true; b->stuck = true; b->off = off;
    b->x = (padx + off) << 8; b->y = (PADY - BS) << 8; b->ux = 0; b->uy = -256;
}

static void new_ball(void)
{
    for (int i = 0; i < NBALL; i++) balls[i].on = false;
    for (int i = 0; i < NPW; i++) pws[i].on = false;
    wide_t = slow_t = sticky_t = 0;
    padw = 28;
    ball_to_paddle(&balls[0], padw / 2 - BS / 2);
}

static void spawn_pw(int x, int y)
{
    for (int i = 0; i < NPW; i++)
        if (!pws[i].on) {
            pws[i].on = true; pws[i].x = x; pws[i].y = y; pws[i].type = rb->rand() & 3;
            return;
        }
}

static void hit_block(int r, int c)
{
    struct block *b = &blk[r][c];
    if (b->kind == K_ROOT) return;
    if (--b->hp > 0) { score += 10; return; }
    score += b->kind == K_MUSH ? 30 : b->kind == K_BARK ? 20 : 10;
    if (b->kind == K_MUSH || (rb->rand() % 9) == 0) spawn_pw(c * BW + 2, BY0 + r * BH);
    b->kind = K_NONE;
    left_blocks--;
}

/* is the ball box at pixel (x,y) inside a block? returns r*8+c or -1 */
static int box_block(int x, int y)
{
    for (int k = 0; k < 4; k++) {
        int px = x + ((k & 1) ? BS - 1 : 0), py = y + ((k & 2) ? BS - 1 : 0);
        int r = (py - BY0) / BH, c = px / BW;
        if (py < BY0 || r >= BROWS || c < 0 || c >= BCOLS) continue;
        if (blk[r][c].kind != K_NONE) return r * BCOLS + c;
    }
    return -1;
}

static void launch_balls(void)
{
    for (int i = 0; i < NBALL; i++)
        if (balls[i].on && balls[i].stuck) {
            int z = (balls[i].off + BS / 2) * 9 / padw;
            if (z < 0) z = 0;
            if (z > 8) z = 8;
            if (z == 4) z = 5;
            balls[i].stuck = false; balls[i].ux = ang_s[z]; balls[i].uy = -ang_c[z];
        }
}

static void triple(void)
{
    int src = -1;
    for (int i = 0; i < NBALL; i++) if (balls[i].on && !balls[i].stuck) { src = i; break; }
    if (src < 0) return;
    for (int i = 0, k = 0; i < NBALL && k < 2; i++)
        if (!balls[i].on) {
            balls[i] = balls[src];
            balls[i].ux = k ? 181 : -181; balls[i].uy = -181;
            k++;
        }
}

static void apply_pw(int t)
{
    score += 25;
    switch (t) {
    case P_WIDE: wide_t = 25 * 15; break;
    case P_TRIPLE: triple(); break;
    case P_SLOW: slow_t = 25 * 8; break;
    default: sticky_t = 25 * 12;
    }
}

static void paddle_bounce(struct ball *b, int bx)
{
    int z = (bx + BS / 2 - padx) * 9 / padw;
    if (z < 0) z = 0;
    if (z > 8) z = 8;
    b->y = (PADY - BS) << 8;
    if (sticky_t > 0) {
        b->stuck = true;
        b->off = bx - padx;
        return;
    }
    if (z == 4) z = (rb->rand() & 1) ? 3 : 5;      /* never a dead-straight loop */
    b->ux = ang_s[z]; b->uy = -ang_c[z];
}

/* returns false when the ball fell off the bottom */
static bool move_ball(struct ball *b)
{
    int sp = base_speed();
    int n = sp / 256 + 1;
    for (int s = 0; s < n; s++) {
        int dx = sp * b->ux / 256 / n, dy = sp * b->uy / 256 / n;
        int nx = b->x + dx, ny, ix, iy, k;
        ix = nx >> 8; iy = b->y >> 8;
        if (ix < 0 || ix + BS > LCD_WIDTH) { b->ux = -b->ux; nx = b->x; }
        else if ((k = box_block(ix, iy)) >= 0) {
            hit_block(k / BCOLS, k % BCOLS); b->ux = -b->ux; nx = b->x;
        }
        b->x = nx;
        ix = b->x >> 8;
        ny = b->y + dy;
        iy = ny >> 8;
        if (iy < TOP) { b->uy = -b->uy; ny = b->y; }
        else if ((k = box_block(ix, iy)) >= 0) {
            hit_block(k / BCOLS, k % BCOLS); b->uy = -b->uy; ny = b->y;
        } else if (b->uy > 0 && iy + BS >= PADY && (b->y >> 8) + BS <= PADY + 3 &&
                   ix + BS > padx && ix < padx + padw) {
            paddle_bounce(b, ix);
            return true;
        }
        b->y = ny;
        if ((b->y >> 8) >= GROUND) return false;
        if (b->uy > -48 && b->uy < 48) b->uy = b->uy < 0 ? -48 : 48;
    }
    return true;
}

/* ---------- drawing ---------- */
static void draw_block(int r, int c)
{
    const struct block *b = &blk[r][c];
    int x = c * BW, y = BY0 + r * BH;
    switch (b->kind) {
    case K_LEAF:
        fwf_rrect(x, y, BW, BH, 2, C_DGREEN);
        fwf_rrect(x + 1, y + 1, BW - 2, BH - 2, 2, C_GREEN);
        fwf_rect(x + 3, y + 3, BW - 6, 1, C_LEAF2);
        fwf_px(x + 5, y + 2, C_LEAF2); fwf_px(x + 8, y + 4, C_LEAF2);
        break;
    case K_BARK:
        fwf_rrect(x, y, BW, BH, 2, C_BROWN);
        fwf_rrect(x + 1, y + 1, BW - 2, BH - 2, 2, b->hp > 1 ? C_BARK : C_BARK2);
        fwf_rect(x + 3, y + 2, 1, 4, C_BROWN); fwf_rect(x + 9, y + 3, 1, 4, C_BROWN);
        fwf_rect(x + 12, y + 1, 1, 3, C_BROWN);
        if (b->hp < 2) { fwf_rect(x + 5, y + 2, 4, 1, C_CREAM); fwf_rect(x + 7, y + 3, 1, 3, C_CREAM); }
        break;
    case K_MUSH:
        fwf_rrect(x, y, BW, BH, 2, C_BROWN);
        fwf_rrect(x + 1, y + 1, BW - 2, BH - 3, 2, C_RED);
        fwf_rect(x + 6, y + BH - 3, 4, 2, C_CREAM);
        fwf_rect(x + 3, y + 2, 2, 2, C_WHITE); fwf_rect(x + 11, y + 3, 2, 2, C_WHITE);
        fwf_rect(x + 7, y + 2, 2, 1, C_WHITE);
        break;
    case K_ROOT:
        fwf_rrect(x, y, BW, BH, 2, C_BROWN);
        fwf_rrect(x + 1, y + 1, BW - 2, BH - 2, 2, C_ROOT);
        fwf_rect(x + 2, y + 2, 6, 1, C_GREY); fwf_rect(x + 7, y + 4, 6, 1, C_GREY);
        break;
    default: break;
    }
}

static void draw_pw(const struct pwr *p)
{
    static const char letter[4][2] = { "W", "3", "S", "G" };
    fb_data col = p->type == P_WIDE ? C_GREEN : p->type == P_TRIPLE ? C_ORANGE
                : p->type == P_SLOW ? rgb(0x5a9ad8) : C_GOLD;
    fwf_rrect(p->x, p->y, 12, 9, 2, C_BROWN);
    fwf_rrect(p->x + 1, p->y + 1, 10, 7, 2, col);
    fwf_text(p->x + 3, p->y, letter[p->type], C_WHITE);
}

static void draw_ball(const struct ball *b)
{
    int x = b->x >> 8, y = b->y >> 8;
    fwf_rect(x + 1, y, BS - 2, BS, C_BROWN);
    fwf_rect(x, y + 1, BS, BS - 2, C_BROWN);
    fwf_px(x + 1, y + 1, C_ORANGE); fwf_px(x + 3, y + 1, C_ORANGE);
    fwf_px(x + 2, y + 2, C_GOLD); fwf_px(x + 1, y + 3, C_ORANGE); fwf_px(x + 3, y + 3, C_ORANGE);
}

static void draw_log(int x, int y, int w)
{
    fwf_rrect(x, y, w, PADH, 2, C_BROWN);
    fwf_rrect(x + 1, y + 1, w - 2, PADH - 2, 2, C_BARK);
    for (int i = 6; i < w - 4; i += 7) fwf_rect(x + i, y + 2, 3, 1, C_BARK2);
    fwf_rect(x + 1, y + 1, 3, PADH - 2, C_CREAM);       /* sawn ends */
    fwf_rect(x + w - 4, y + 1, 3, PADH - 2, C_CREAM);
    fwf_px(x + 2, y + 2, C_SAND); fwf_px(x + w - 3, y + 2, C_SAND);
}

static void draw_hud(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, TOP, C_NAVY);
    rb->snprintf(b, sizeof(b), "%d", score);
    fwf_text(3, 2, b, C_CREAM);
    rb->snprintf(b, sizeof(b), "Lv%d", level);
    fwf_textc(62, 2, b, C_GOLD);
    for (int i = 0; i < lives; i++) fwf_blit(LCD_WIDTH - 10 - i * 9, 2, 8, 8, fox8, false);
}

static void draw_scene(void)
{
    for (int i = 0; i < 5; i++)           /* dusk sky, five soft bands */
        fwf_rect(0, TOP + i * 28, LCD_WIDTH, 28, rgb(0x2c3268 + (4 - i) * 0x040608));
    for (int i = 0; i < 14; i++)
        fwf_px((i * 37 + 11) % LCD_WIDTH, 90 + (i * 23) % 50, rgb(0x5a62a8));
    fwf_rect(0, GROUND, LCD_WIDTH, LCD_HEIGHT - GROUND, C_GREEN);
    fwf_rect(0, GROUND, LCD_WIDTH, 2, C_DGREEN);
    for (int x = 3; x < LCD_WIDTH; x += 9) fwf_rect(x, GROUND + 4, 2, 3, C_DGREEN);
    for (int r = 0; r < BROWS; r++)
        for (int c = 0; c < BCOLS; c++) draw_block(r, c);
    for (int i = 0; i < NPW; i++) if (pws[i].on) draw_pw(&pws[i]);
    draw_log(padx, PADY, padw);
    for (int i = 0; i < NBALL; i++) if (balls[i].on) draw_ball(&balls[i]);
    draw_hud();
    {
        int x = 2;
        if (wide_t > 0) { fwf_text(x, GROUND + 1, "W", C_GOLD); x += 8; }
        if (slow_t > 0) { fwf_text(x, GROUND + 1, "S", C_SKY); x += 8; }
        if (sticky_t > 0) { fwf_text(x, GROUND + 1, "G", C_GOLD); x += 8; }
    }
}

static void banner(const char *a, const char *b)
{
    fwf_panel(14, 84, LCD_WIDTH - 28, b ? 34 : 22, C_CREAM);
    fwf_textc(LCD_WIDTH / 2, 90, a, C_ORANGE);
    if (b) fwf_textc(LCD_WIDTH / 2, 90 + font_h + 4, b, C_BROWN);
}

static const char *const help_lines[] = {
    "Left/Right: slide", "the log. UP: launch", "the pinecone.", "Break every block.",
    "Mushrooms drop gifts:", "W wide  3 triple", "S slow   G sticky", "Roots never break.", "SELECT = pause." };

static void wait_frames(int n)
{
    long dl = *rb->current_tick + FRAME;
    while (n-- > 0 && !fwf_usb) fwf_pump(&dl);
}

static int play(void)
{
    long dl;
    int r;
    score = 0; lives = 3; level = 1; padx = (LCD_WIDTH - 28) / 2;
    rb->srand((unsigned)*rb->current_tick);
    for (;;) {
        load_layout(level);
        new_ball();
        {
            char b[16];
            rb->snprintf(b, sizeof(b), "Level %d", level);
            draw_scene();
            banner(b, NULL);
        }
        rb->lcd_update();
        wait_frames(40);
        dl = *rb->current_tick + FRAME;
        for (;;) {
            bool lost;
            draw_scene();
            if (balls[0].on && balls[0].stuck) fwf_textc(LCD_WIDTH / 2, 120, "UP: launch", C_CREAM);
            rb->lcd_update();
            fwf_pump(&dl);
            if (fwf_usb) return FWF_USB;
            if (fwf_sel) {
                static const char *const items[] = { "Resume", "How to play", "Quit" };
                for (;;) {
                    draw_scene();
                    r = fwf_menu("Paused", items, 3, 84);
                    if (r == FWF_USB) return FWF_USB;
                    if (r != 1) break;
                    draw_scene();
                    fwf_help("How to play", help_lines, 9);
                    if (fwf_usb) return FWF_USB;
                }
                if (r == 2) { best_shown = fwf_finish(GAME, score); return 0; }
                dl = *rb->current_tick + FRAME;
                continue;
            }
            frame_no++;
            /* paddle */
            if (wide_t > 0 && --wide_t == 0 && padx + 28 > LCD_WIDTH) padx = LCD_WIDTH - 28;
            if (slow_t > 0) slow_t--;
            if (sticky_t > 0 && --sticky_t == 0) launch_balls();
            padw = wide_t > 0 ? 44 : 28;
            padx += fwf_lr * 4;
            if (padx < 0) padx = 0;
            if (padx + padw > LCD_WIDTH) padx = LCD_WIDTH - padw;
            if (fwf_dir == 0) launch_balls();
            /* balls */
            lost = true;
            for (int i = 0; i < NBALL; i++) {
                struct ball *b = &balls[i];
                if (!b->on) continue;
                if (b->stuck) {
                    if (b->off > padw - BS) b->off = padw - BS;
                    b->x = (padx + b->off) << 8; b->y = (PADY - BS) << 8;
                    lost = false;
                } else if (move_ball(b)) lost = false;
                else b->on = false;
            }
            /* power-ups */
            for (int i = 0; i < NPW; i++) {
                struct pwr *p = &pws[i];
                if (!p->on) continue;
                p->y += 2 - (frame_no & 1);
                if (p->y + 9 >= PADY && p->y <= PADY + PADH && p->x + 12 > padx && p->x < padx + padw) {
                    p->on = false; apply_pw(p->type);
                } else if (p->y >= GROUND) p->on = false;
            }
            if (left_blocks <= 0) {
                char b[24];
                score += 50 * level;
                best_shown = fwf_finish(GAME, score);
                draw_scene();
                rb->snprintf(b, sizeof(b), "Score %d", score);
                banner("Level clear!", b);
                rb->lcd_update();
                wait_frames(60);
                level++;
                break;
            }
            if (lost) {
                if (--lives <= 0) {
                    char b[24];
                    lives = 0;
                    best_shown = fwf_finish(GAME, score);
                    draw_scene();
                    fwf_panel(10, 56, LCD_WIDTH - 20, 58, C_CREAM);
                    fwf_textc(LCD_WIDTH / 2, 62, "Game over", C_ORANGE);
                    rb->snprintf(b, sizeof(b), "Score %d", score);
                    fwf_textc(LCD_WIDTH / 2, 76, b, C_BROWN);
                    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
                    fwf_textc(LCD_WIDTH / 2, 88, b, C_BROWN);
                    fwf_textc(LCD_WIDTH / 2, 101, "[SELECT]", C_GREY);
                    rb->lcd_update();
                    do {
                        fwf_pump(&dl);
                        if (fwf_usb) return FWF_USB;
                    } while (!fwf_sel);
                    return 0;
                }
                new_ball();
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
    fwf_panel(8, 8, LCD_WIDTH - 16, 36, C_CREAM);
    fwf_textc(LCD_WIDTH / 2 + 1, 13, "Leaf", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 12, "Leaf", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2 + 1, 27, "Breaker", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 26, "Breaker", C_ORANGE);
    fwf_blit(48, 54, 32, 32, fox_big, false);
    for (int i = 0; i < 4; i++) fwf_rect(8 + i * 3, 70 + i * 4, 3, 3, C_GOLD);
    draw_log(44, 84, 40);
    fwf_rect(100, 66, 5, 5, C_BROWN);
    fwf_rect(101, 67, 3, 3, C_ORANGE);
    rb->snprintf(b, sizeof(b), "Best %d", best_shown);
    fwf_textc(LCD_WIDTH / 2, LCD_HEIGHT - 12, b, C_CREAM);
}

enum plugin_status plugin_start(const void *param)
{
    fwf_level_ptr = &level;
    static const char *const items[] = { "Play", "How to play", "Quit" };
    int r, played = 0;
    (void)param;
    fwf_init();
    fwf_load_pet();
    for (int i = 0; i < 1024; i++) fox_big[i] = pet32[i];
    fwf_pet_scaled(fox10, 10);
    fwf_pet_scaled(fox8, 8);
    C_BARK = rgb(0x8a5a3c); C_BARK2 = rgb(0x6a4128); C_ROOT = rgb(0x4a3a30); C_LEAF2 = rgb(0x7cc47c);
    best_shown = fwf_best(GAME);
    for (;;) {
        title_screen();
        r = fwf_menu("Menu", items, 3, 124);
        if (r == FWF_USB) return PLUGIN_USB_CONNECTED;
        if (r == 1) {
            title_screen();
            fwf_help("How to play", help_lines, 9);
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
