/* Stump Hop: an original Fox's Woodland Friends arcade mini-game.
 * GENERATED from gen2/{top,body_stumphop,bottom} - edit this file directly from now on.
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#define GAME "stumphop"
#define T1 "Stump"
#define T2 "Hop"
#define CLEAR_TXT "Pyramid done!"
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


#define NR      7
#define HOP     8
#define MAXC    4
#define HELP_N  8

struct act { signed char r, c, pr, pc; int t; bool on; int tmr, n; };

static const signed char DR[4] = { -1, 1, 1, -1 };      /* UP, RIGHT, DOWN, LEFT */
static const signed char DC[4] = { 0, 1, 0, -1 };
static unsigned char st[NR][NR];
static struct act pet, cone[MAXC], sq;
static int mode, goal, fall, want, inv, cone_t, sq_t, cone_step, sq_step, left_;
static bool fell;
static fb_data wood_l, wood_d, wood_t, stcol[3];
static fb_data sq10[100], cone7[49], pet20[400];

static const char *const help_lines[] = {
    "Hop on every stump", "until all show gold.", "UP/RIGHT/DOWN/LEFT", "hop NE/SE/SW/NW",
    "(see the key hint).", "Dodge cones and the", "squirrel; don't fall", "off! SELECT=pause." };

static const char *const sq_art[10] = {
    "..bb....b.", ".bobb..bob", ".bwob..bob", "bbooooboob", ".bbnoooboo",
    "..booooooo", "..booooobo", "..bcccbbb.", "..bcccb...", "..bb.bb..." };

static void g_init(void)
{
    fwf_pet_scaled(pet20, 20);
    wood_l = rgb(0xb5764a); wood_d = rgb(0x7a4426); wood_t = rgb(0x9a6038);
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 10; x++) {
            char ch = sq_art[y][x];
            sq10[y * 10 + x] = ch == 'b' ? C_BROWN : ch == 'o' ? C_ORANGE : ch == 'c' ? C_CREAM :
                               ch == 'w' ? C_WHITE : ch == 'n' ? C_NAVY : CLEAR_PX;
        }
    for (int y = 0; y < 7; y++)
        for (int x = 0; x < 7; x++) {
            int dx = x - 3, dy = y - 3;
            fb_data v = CLEAR_PX;
            if (dx * dx + dy * dy <= 10) v = ((x + y) & 1) ? C_BROWN : rgb(0x9a6038);
            if (dx * dx + dy * dy > 8 && dx * dx + dy * dy <= 10) v = C_BROWN;
            cone7[y * 7 + x] = v;
        }
}

static inline bool on_pyr(int r, int c) { return r >= 0 && r < NR && c >= 0 && c <= r; }
static inline int scx(int r, int c) { return 64 + ((2 * c - r) * 17) / 2; }
static inline int scy(int r) { return 34 + r * 16; }

static void recount(void)
{
    left_ = 0;
    for (int y = 0; y < NR; y++)
        for (int x = 0; x <= y; x++) if (st[y][x] != goal) left_++;
}

static void land(int r, int c)
{
    int o = st[r][c];
    if (mode == 0) { if (st[r][c] < 1) st[r][c] = 1; }
    else if (mode == 1) { if (st[r][c] < 2) st[r][c]++; }
    else st[r][c] = st[r][c] == 1 ? 0 : 1;
    if (st[r][c] > o) add_score(25);
    recount();
}

static void g_level(void)
{
    mode = level < 3 ? 0 : (level & 1) ? 1 : 2;
    goal = mode == 1 ? 2 : 1;
    stcol[0] = rgb(0xece0cc); stcol[1] = goal == 1 ? C_GOLD : C_PINK; stcol[2] = C_GOLD;
    for (int y = 0; y < NR; y++)
        for (int x = 0; x < NR; x++) st[y][x] = 0;
    cone_step = 26 - 2 * level; if (cone_step < 10) cone_step = 10;
    sq_step = 26 - 2 * level; if (sq_step < 12) sq_step = 12;
    for (int i = 0; i < MAXC; i++) cone[i].on = false;
    sq.on = false;
    cone_t = 90; sq_t = level >= 2 ? 300 : 100000;
    pet.r = pet.c = pet.pr = pet.pc = 0; pet.t = 0;
    fall = 0; fell = false; want = -1; inv = 40;
    land(0, 0);
#ifdef FWF_NOFOES                 /* host_sim only: lets a scripted tour reach the clear screen */
    cone_t = sq_t = 100000;
#endif
}

static void g_respawn(void)
{
    pet.r = pet.c = pet.pr = pet.pc = 0; pet.t = 0;
    fall = 0; fell = false; want = -1; inv = 60;
    for (int i = 0; i < MAXC; i++) cone[i].on = false;
    sq.on = false; cone_t = 80; sq_t = level >= 2 ? 250 : 100000;
    die_msg = "Oh no! Again";
}

static void hop_to(struct act *a, int r, int c)
{
    a->pr = a->r; a->pc = a->c; a->r = r; a->c = c; a->t = HOP;
}

/* the squirrel heads for the pet along the stumps */
static void sq_choose(void)
{
    int best = -1;
    long bd = 0;
    for (int d = 0; d < 4; d++) {
        int nr = sq.r + DR[d], nc = sq.c + DC[d];
        long dx, dy, dd;
        if (!on_pyr(nr, nc)) continue;
        dx = scx(nr, nc) - scx(pet.r, pet.c); dy = scy(nr) - scy(pet.r);
        dd = dx * dx + dy * dy * 2 + (rb->rand() & 63);
        if (best < 0 || dd < bd) { best = d; bd = dd; }
    }
    if (best >= 0) { hop_to(&sq, sq.r + DR[best], sq.c + DC[best]); sq.n++; }
}

static int g_step(void)
{
    if (inv > 0) inv--;
    if (fell) {
        fall++;
        if (fall == 1) rb->beep_play(520, 80, 1400);
        if (fall == 6) rb->beep_play(340, 90, 1400);
        if (fall == 12) rb->beep_play(230, 120, 1400);
        if (fall >= 16) return EV_DIED;
        return EV_NONE;
    }
    if (fwf_dir >= 0) want = fwf_dir;
    /* pet hop */
    if (pet.t > 0) {
        if (--pet.t == 0) {
            if (!on_pyr(pet.r, pet.c)) { fell = true; fall = 0; die_msg = "Boing!"; return EV_NONE; }
            land(pet.r, pet.c);
        }
    }
    if (pet.t == 0 && left_ > 0 && want >= 0) {
        hop_to(&pet, pet.r + DR[want], pet.c + DC[want]);
        want = -1;
    }
    if (pet.t == 0 && left_ == 0) { add_score(100 * level); return EV_CLEAR; }
    /* pinecones */
    if (--cone_t <= 0) {
        cone_t = 130 - 10 * level; if (cone_t < 50) cone_t = 50;
        if (pet.t == 0 && pet.r + pet.c == 0) cone_t = 10;
        else
            for (int i = 0; i < MAXC && i < 1 + level / 2; i++)
                if (!cone[i].on) { cone[i].on = true; cone[i].r = cone[i].c = cone[i].pr = cone[i].pc = 0; cone[i].t = 0; cone[i].tmr = cone_step; break; }
    }
    for (int i = 0; i < MAXC; i++) {
        struct act *k = &cone[i];
        if (!k->on) continue;
        if (k->t > 0) { k->t--; continue; }
        if (!on_pyr(k->r, k->c)) { k->on = false; continue; }
        if (--k->tmr <= 0) {
            int c = k->c + (rb->rand() & 1);
            k->tmr = cone_step;
            hop_to(k, k->r + 1, c);
            if (k->r >= NR) add_score(5);
        }
    }
    /* squirrel */
    if (!sq.on && --sq_t <= 0) {
        sq.on = true; sq.r = sq.pr = NR - 1; sq.c = sq.pc = (rb->rand() & 1) ? 0 : NR - 1;
        sq.t = 0; sq.tmr = 30; sq.n = 0;
    }
    if (sq.on) {
        if (sq.t > 0) {
            if (--sq.t == 0) {
                if (!on_pyr(sq.r, sq.c)) { sq.on = false; sq_t = 400; }
                else { st[sq.r][sq.c] = 0; recount(); }
            }
        } else if (--sq.tmr <= 0) {
            sq.tmr = sq_step;
            if (sq.n >= 14) { sq.on = false; sq_t = 450; }
            else sq_choose();
        }
    }
    /* bumps */
    if (inv == 0 && pet.t == 0) {
        for (int i = 0; i < MAXC; i++)
            if (cone[i].on && cone[i].t == 0 && cone[i].r == pet.r && cone[i].c == pet.c) return EV_DIED;
        if (sq.on && sq.t == 0 && sq.r == pet.r && sq.c == pet.c) return EV_DIED;
    }
    return EV_NONE;
}

/* ---------- drawing ---------- */
static void draw_stump(int r, int c)
{
    int cx = scx(r, c), cy = scy(r);
    for (int dx = -8; dx < 8; dx++) {
        int ax = dx < 0 ? -dx : dx + 1, h = 4 - ax / 2;           /* half height of the diamond here */
        fwf_rect(cx + dx, cy - h, 1, 2 * h, stcol[st[r][c]]);
        fwf_rect(cx + dx, cy + h, 1, 8, dx < 0 ? wood_l : wood_d);
        if (((dx + 8) % 5) == 2) fwf_rect(cx + dx, cy + h + 2, 1, 5, wood_t);
        fwf_px(cx + dx, cy + h + 8, C_BROWN);
        fwf_px(cx + dx, cy - h - (h ? 0 : 1) , C_BROWN);
    }
}

static void spot(const struct act *a, int *x, int *y)
{
    int x1 = scx(a->r, a->c), y1 = scy(a->r), tt = HOP - a->t;
    if (a->t > 0) {
        int x0 = scx(a->pr, a->pc), y0 = scy(a->pr);
        *x = x0 + (x1 - x0) * tt / HOP;
        *y = y0 + (y1 - y0) * tt / HOP - tt * (HOP - tt) * 3 / HOP;
    } else { *x = x1; *y = y1; }
}

static void draw_hud(void)
{
    char b[24];
    fwf_rect(0, 0, LCD_WIDTH, 12, C_NAVY);
    rb->snprintf(b, sizeof(b), "%d", score);
    fwf_text(3, 2, b, C_CREAM);
    rb->snprintf(b, sizeof(b), "Lv%d", level);
    fwf_textc(62, 2, b, C_GOLD);
    for (int i = 0; i < lives; i++) fwf_blit(LCD_WIDTH - 10 - i * 9, 2, 8, 8, pet8, false);
    fwf_rect(0, 150, LCD_WIDTH, 10, C_NAVY);
    rb->snprintf(b, sizeof(b), "Best %d  Left %d", best_shown, left_);
    fwf_textc(LCD_WIDTH / 2, 151, b, C_SAND);
    /* key hint: which key hops where (NW NE / SW SE) */
    fwf_text(1, 14, "LT", C_BROWN);  fwf_text(25, 14, "UP", C_BROWN);
    fwf_text(1, 36, "DN", C_BROWN);  fwf_text(25, 36, "RT", C_BROWN);
    for (int dy = -3; dy <= 3; dy++) {
        int w = 6 - (dy < 0 ? -dy : dy) * 2;
        fwf_rect(20 - w, 28 + dy, 2 * w, 1, C_WHITE);
    }
    fwf_blit(16, 23, 8, 8, pet8, false);
    /* goal */
    fwf_textc(110, 15, "Goal", C_BROWN);
    for (int i = 0; i < (mode == 1 ? 2 : 1); i++) {
        int gx = 110 - (mode == 1 ? 9 : 0) + i * 18;
        for (int dy = -3; dy <= 3; dy++) {
            int w = 6 - (dy < 0 ? -dy : dy) * 2;
            fwf_rect(gx - w, 31 + dy, 2 * w, 1, stcol[mode == 1 ? 1 + i : 1]);
        }
    }
    if (mode == 2) fwf_textc(110, 38, "flip!", C_RED);
    if (mode == 1) fwf_textc(110, 38, "2 hops", C_RED);
}

static void g_draw(bool show_pet)
{
    int x, y;
    fwf_rect(0, 12, LCD_WIDTH, 138, rgb(0xcfe8b4));
    for (int i = 0; i < 18; i++) fwf_px((i * 37 + 5) % LCD_WIDTH, 20 + (i * 53) % 125, rgb(0xb4d894));
    for (int r = 0; r < NR; r++)
        for (int c = 0; c <= r; c++) draw_stump(r, c);
    for (int i = 0; i < MAXC; i++)
        if (cone[i].on && (on_pyr(cone[i].r, cone[i].c) || cone[i].t > 0)) {
            spot(&cone[i], &x, &y);
            fwf_blit(x - 3, y - 6, 7, 7, cone7, false);
        }
    if (sq.on) {
        spot(&sq, &x, &y);
        fwf_blit(x - 5, y - 10, 10, 10, sq10, scx(pet.r, pet.c) < x);
    }
    if (show_pet && !(fell && fall > 12)) {
        spot(&pet, &x, &y);
        if (fell) y += fall * 3 - (fall < 4 ? 4 - fall : 0);
        if (!(inv > 0 && ((frame_no >> 1) & 1)))
            fwf_blit(x - 5, y - 10, 10, 10, pet10, false);
    }
    draw_hud();
}

static void g_title_art(void)
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c <= r; c++) {
            int cx = 64 + (2 * c - r) * 9 + (r == 0 ? 0 : 0), cy = 62 + r * 9;
            fb_data col = (r + c) & 1 ? C_GOLD : C_SAND;
            for (int dx = -8; dx < 8; dx++) {
                int ax = dx < 0 ? -dx : dx + 1, h = 4 - ax / 2;
                fwf_rect(cx + dx, cy - h, 1, 2 * h, col);
                fwf_rect(cx + dx, cy + h, 1, 5, dx < 0 ? rgb(0xb5764a) : rgb(0x7a4426));
            }
        }
    fwf_blit(54, 36, 20, 20, pet20, false);
    fwf_blit(10, 54, 10, 10, sq10, false);
    fwf_blit(108, 60, 7, 7, cone7, false);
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
