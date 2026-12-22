/* Fox's Woodland Friends: a virtual pet for the YP3. Entry point, screens, input.
 *
 * The firmware launches this at boot and powers off when it exits, so there
 * is no "Quit": leaving means "Sleep/Off", which saves and returns. */
#include "woodland.h"

/* ------------------------------------------------------------------ input */

static long last_autosave;
static int held_mask;

static void save_cb(void *p)
{
    (void)p;
    pet_save();
}

int wg_held(void) { return held_mask; }

int wg_key(int timeout)
{
    long ev = rb->button_get_w_tmo(timeout);
    int st = rb->button_status();

    held_mask = 0;
    if (st & BUTTON_LEFT) held_mask |= 1;
    if (st & BUTTON_RIGHT) held_mask |= 2;
    pet_tick_session();
    if (sv.created && TIME_AFTER(*rb->current_tick, last_autosave + 120 * HZ)) {
        last_autosave = *rb->current_tick;
        pet_save();
    }
    if (ev == BUTTON_NONE)
        return K_NONE;
    if (ev & SYS_EVENT) {
        /* USB connect and shutdown run save_cb first; battery updates save now */
        if (ev == SYS_BATTERY_UPDATE || ev == SYS_POWEROFF || ev == SYS_USB_CONNECTED)
            pet_save();
        rb->default_event_handler_ex(ev, save_cb, NULL);
        return K_NONE;
    }
    if (ev & BUTTON_REL)
        return K_NONE;
    bool rep = ev & BUTTON_REPEAT;
    switch (ev & ~BUTTON_REPEAT) {
    case BUTTON_UP: return K_UP;
    case BUTTON_DOWN: return K_DOWN;
    case BUTTON_LEFT: return K_LEFT;
    case BUTTON_RIGHT: return K_RIGHT;
    case BUTTON_SELECT: return rep ? K_NONE : K_OK;
    case BUTTON_VOL_DOWN:
    case BUTTON_POWER: return rep ? K_NONE : K_BACK;
    case BUTTON_VOL_UP: return rep ? K_NONE : K_MENU;
    }
    return K_NONE;
}

static const char *const species_name[NSPECIES] = { "Fox", "Hedgehog", "Owl" };
static const char *const species_desc[NSPECIES] = { "Bold and curious", "Shy and sweet", "Wise night owl" };
static const char *const default_name[NSPECIES] = { "Rusty", "Bramble", "Hoot" };
static const char *const outfit_name[4] = { "None", "Scarf", "Tunic", "Overalls" };
static const char *const acc_name[4] = { "None", "Flower", "Glasses", "Acorn hat" };
static const char *const stage_name[] = { "Egg", "Baby", "Child", "Teen", "Adult" };
static const int stage_size[] = { 40, 32, 44, 54, 64 };

/* a small centred message on top of whatever is drawn */
void wg_message(const char *l1, const char *l2, int ticks)
{
    int w = gfx_text_w(l1);
    if (l2 && gfx_text_w(l2) > w)
        w = gfx_text_w(l2);
    w += 14;
    int h = l2 ? 2 * font_h + 12 : font_h + 10;
    int x = (WG_W - w) / 2, y = 54;
    gfx_panel(x, y, w, h, col_cream);
    gfx_text_c(WG_W / 2, y + 5, l1, col_brown);
    if (l2)
        gfx_text_c(WG_W / 2, y + 7 + font_h, l2, col_brown);
    gfx_update();
    long end = *rb->current_tick + ticks;
    while (!TIME_AFTER(*rb->current_tick, end))
        if (wg_key(HZ / 10) == K_OK && ticks > HZ)
            break;
}

/* ------------------------------------------------------------------ list menu */

struct li {
    char text[24];
    char right[10];
    int icon;                  /* -1 = none */
};

static void draw_list_frame(const char *title, bool night)
{
    gfx_scene(night);
    gfx_panel(2, 2, WG_W - 4, 16, col_orange);
    gfx_text_c(WG_W / 2, 6, title, col_cream);
}

/* generic list; draw_extra paints a preview under the title (y 20..top) */
static int run_list(const char *title, struct li *it, int n, int top, int sel,
                    void (*extra)(int sel))
{
    int rowh = 18, vis = (WG_H - top - 4) / rowh, first = 0;
    for (;;) {
        draw_list_frame(title, false);
        if (extra)
            extra(sel);
        if (sel < first) first = sel;
        if (sel >= first + vis) first = sel - vis + 1;
        gfx_panel(2, top, WG_W - 4, vis * rowh + 3, col_cream);
        for (int i = 0; i < vis && first + i < n; i++) {
            int y = top + 2 + i * rowh, k = first + i;
            if (k == sel)
                gfx_rrect(4, y, WG_W - 8, rowh - 1, 2, gfx_rgb(0xfbc78a));
            int x = 8;
            if (it[k].icon >= 0) {
                gfx_icon(it[k].icon, 7, y);
                x = 26;
            }
            gfx_text(x, y + (rowh - font_h) / 2, it[k].text, col_brown);
            if (it[k].right[0])
                gfx_text(WG_W - 8 - gfx_text_w(it[k].right), y + (rowh - font_h) / 2, it[k].right, col_brown);
        }
        gfx_update();
        switch (wg_key(HZ / 5)) {
        case K_UP: sel = (sel + n - 1) % n; break;
        case K_DOWN: sel = (sel + 1) % n; break;
        case K_OK: return sel;
        case K_BACK: return -1;
        }
    }
}

/* ------------------------------------------------------------------ new game */

static void preview_pet(int x, int y, int size, int sp, int var, int outfit, int acc, int face)
{
    gfx_rrect(x - 4, y + size - 3, size + 8, 8, 3, gfx_rgb(0x5a9a4a));    /* a patch of grass */
    gfx_pet(x, y, size, sp, var, outfit, acc, face, false);
}

static int screen_species(int sel)
{
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Choose a friend", col_cream);
        for (int i = 0; i < NSPECIES; i++) {
            int x = 3 + i * 41;
            gfx_panel(x, 26, 39, 64, i == sel ? gfx_rgb(0xfbc78a) : col_cream);
            gfx_pet(x + 3, 30, 32, i, 0, 0, 0, i == sel ? FACE_HAPPY : FACE_NEUTRAL, false);
            gfx_text_c(x + 19, 74, i == SP_HEDGEHOG ? "Hedgie" : species_name[i], col_brown);
        }
        gfx_panel(2, 98, WG_W - 4, 34, col_cream);
        gfx_text_c(WG_W / 2, 104, species_name[sel], col_brown);
        gfx_text_c(WG_W / 2, 116, species_desc[sel], col_brown);
        gfx_text_c(WG_W / 2, 144, "OK to choose", col_cream);
        gfx_update();
        switch (wg_key(HZ / 5)) {
        case K_LEFT: sel = (sel + NSPECIES - 1) % NSPECIES; break;
        case K_RIGHT: sel = (sel + 1) % NSPECIES; break;
        case K_OK: return sel;
        }
    }
}

static bool screen_customise(int sp, int *var, int *outfit, int *acc)
{
    int row = 0;
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Make it yours", col_cream);
        preview_pet(32, 24, 64, sp, *var, *outfit, *acc, FACE_HAPPY);
        gfx_panel(2, 96, WG_W - 4, 60, col_cream);
        static const char *const lab[3] = { "Colour", "Outfit", "Extra" };
        for (int r = 0; r < 4; r++) {
            int y = 99 + r * 14;
            if (r == row)
                gfx_rrect(4, y - 1, WG_W - 8, 13, 2, gfx_rgb(0xfbc78a));
            if (r == 3) {
                gfx_text_c(WG_W / 2, y + 2, "Next >", col_brown);
                continue;
            }
            gfx_text(8, y + 2, lab[r], col_brown);
            if (r == 0) {
                for (int k = 0; k < 4; k++) {
                    fb_data c = gfx_rgb(wg_pet_pal[sp][k][2]);
                    gfx_rect(58 + k * 15, y + (k == *var ? 0 : 1), 12, k == *var ? 11 : 9, col_brown);
                    gfx_rect(59 + k * 15, y + (k == *var ? 1 : 2), 10, k == *var ? 9 : 7, c);
                }
            } else {
                const char *s = r == 1 ? outfit_name[*outfit] : acc_name[*acc];
                gfx_text(56, y + 2, "<", col_brown);
                gfx_text(66, y + 2, s, col_brown);
                gfx_text(WG_W - 12, y + 2, ">", col_brown);
            }
        }
        gfx_update();
        int k = wg_key(HZ / 5);
        int *v = row == 0 ? var : row == 1 ? outfit : acc;
        int mx = row == 0 ? 4 : 4;
        switch (k) {
        case K_UP: row = (row + 3) % 4; break;
        case K_DOWN: row = (row + 1) % 4; break;
        case K_LEFT: if (row < 3) *v = (*v + mx - 1) % mx; break;
        case K_RIGHT: if (row < 3) *v = (*v + 1) % mx; break;
        case K_OK: if (row == 3) return true; row++; break;
        case K_BACK: return false;
        }
    }
}

static bool screen_name(int sp, int var, int outfit, int acc, char *name)
{
    static const char set[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const int nset = sizeof(set) - 1;
    int idx[NAME_LEN], cur = 0;
    rb->memset(idx, 0, sizeof(idx));
    for (int i = 0; i < NAME_LEN && default_name[sp][i]; i++) {
        const char *p = rb->strchr(set, default_name[sp][i]);
        idx[i] = p ? (int)(p - set) : 0;
    }
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Name your friend", col_cream);
        preview_pet(40, 30, 48, sp, var, outfit, acc, FACE_HAPPY);
        gfx_panel(2, 92, WG_W - 4, 44, col_cream);
        for (int i = 0; i < NAME_LEN; i++) {
            int x = 6 + i * 15;
            gfx_rrect(x, 100, 14, 18, 2, i == cur ? col_orange : col_brown);
            gfx_rrect(x + 1, 101, 12, 16, 1, i == cur ? gfx_rgb(0xfbc78a) : gfx_rgb(0xfffaf0));
            char s[2] = { set[idx[i]], 0 };
            gfx_text(x + 4, 105, s, col_brown);
        }
        gfx_text_c(WG_W / 2, 122, "Up/Down letter", col_brown);
        gfx_text_c(WG_W / 2, 146, "OK when done", col_cream);
        gfx_update();
        switch (wg_key(HZ / 5)) {
        case K_LEFT: cur = (cur + NAME_LEN - 1) % NAME_LEN; break;
        case K_RIGHT: cur = (cur + 1) % NAME_LEN; break;
        case K_UP: idx[cur] = (idx[cur] + 1) % nset; break;
        case K_DOWN: idx[cur] = (idx[cur] + nset - 1) % nset; break;
        case K_BACK: return false;
        case K_OK: {
            int n = 0;
            for (int i = 0; i < NAME_LEN; i++)
                name[i] = set[idx[i]];
            name[NAME_LEN] = 0;
            while (name[0] == ' ')               /* trim */
                rb->memmove(name, name + 1, NAME_LEN);
            for (n = rb->strlen(name); n > 0 && name[n - 1] == ' '; n--)
                name[n - 1] = 0;
            if (!name[0])
                rb->strlcpy(name, default_name[sp], NAME_LEN + 1);
            return true;
        }
        }
    }
}

static void new_game(void)
{
    int sp = 0, var = 0, outfit = 0, acc = 0, step = 0;
    char name[NAME_LEN + 1];
    for (;;) {
        if (step == 0) {
            sp = screen_species(sp);
            step = 1;
        } else if (step == 1) {
            step = screen_customise(sp, &var, &outfit, &acc) ? 2 : 0;
        } else if (screen_name(sp, var, outfit, acc, name)) {
            break;
        } else {
            step = 1;
        }
    }
    pet_new(sp, var, outfit, acc, name);
    pet_save();
}

static void title_screen(bool wait)
{
    long end = *rb->current_tick + 3 * HZ;
    for (;;) {
        gfx_scene(true);
        gfx_logo(0, 10);
        gfx_pet(48, 76, 32, (sv.created ? sv.species : SP_FOX),
                sv.created ? sv.variant : 0, 0, 0, FACE_HAPPY, false);
        if ((*rb->current_tick / (HZ / 2)) & 1)
            gfx_text_c(WG_W / 2, 130, wait ? "Press OK" : "Loading...", col_cream);
        gfx_update();
        int k = wg_key(HZ / 4);
        if (wait ? k == K_OK : TIME_AFTER(*rb->current_tick, end))
            return;
        if (!wait && k == K_OK)
            return;
    }
}

/* ------------------------------------------------------------------ main screen */

static int override_face = -1;
static long override_until;
static char note[32];
static long note_until;

static void set_note(const char *s)
{
    rb->strlcpy(note, s, sizeof(note));
    note_until = *rb->current_tick + 2 * HZ;
}

static void set_face(int f, int ticks)
{
    override_face = f;
    override_until = *rb->current_tick + ticks;
}

static int cur_face(void)
{
    long t = *rb->current_tick;
    if (override_face >= 0 && !TIME_AFTER(t, override_until))
        return override_face;
    int f = pet_mood();
    if (f == FACE_NEUTRAL && (t / 10) % 37 == 0)
        return FACE_BLINK;
    return f;
}

static const int menu_icon[5] = { IC_APPLE, IC_BALL, IC_MOON, IC_DROP, IC_STAR };
static const char *const menu_label[5] = { "Feed", "Play", "Sleep", "Wash", "More" };
static const int need_icon[N_COUNT] = { IC_APPLE, IC_HEART, IC_BOLT, IC_DROP };
static const uint32_t need_col[N_COUNT] = { 0xe0605a, 0xf06a9a, 0xe8b02c, 0x4a9ad8 };

/* the pet sprite on the scene, with the bounce and sway */
static void draw_pet_main(int dx, int dy)
{
    int st = pet_stage(), size = stage_size[st], feet = 100;
    long t = *rb->current_tick;
    int bob = sv.sleeping ? 0 : ((t / (HZ / 2)) & 1);
    int x = (WG_W - size) / 2 + dx, y = feet - size - bob + dy;
    if (st == ST_EGG)
        x += ((t / (HZ / 3)) % 4 == 0) ? 2 : ((t / (HZ / 3)) % 4 == 2) ? -2 : 0;
    gfx_rrect(WG_W / 2 - size / 2 - 2 + dx, feet - 2, size + 4, 5, 2, sv.sleeping ? gfx_rgb(0x1e4030) : gfx_rgb(0x5aa050));
    gfx_pet(x, y, size, sv.species, sv.variant, sv.outfit, sv.acc, cur_face(), st == ST_EGG);
}

static void draw_main_nu(int sel)
{
    char buf[40];
    int st = pet_stage();
    gfx_scene(sv.sleeping);
    gfx_panel(2, 2, WG_W - 4, 18, col_cream);
    gfx_text(8, 7, sv.name, col_brown);
    rb->snprintf(buf, sizeof(buf), "%s", stage_name[st]);
    gfx_text(8 + gfx_text_w(sv.name) + 8, 7, buf, col_orange);
    rb->snprintf(buf, sizeof(buf), "%d", sv.coins);
    gfx_text(WG_W - 8 - gfx_text_w(buf), 7, buf, col_brown);
    gfx_icon(IC_COIN, WG_W - 10 - gfx_text_w(buf) - 14, 3);
    draw_pet_main(0, 0);
    if (sv.sleeping) {
        int ph = (*rb->current_tick / HZ) % 3;
        gfx_text(84 + ph * 6, 40 - ph * 6, "z", col_cream);
        gfx_text(96 + ph * 3, 34 - ph * 4, "Z", col_cream);
    }
    /* message line */
    const char *msg = NULL;
    if (*note && !TIME_AFTER(*rb->current_tick, note_until))
        msg = note;
    else if (st == ST_EGG)
        msg = "A warm egg...";
    else if (pet_school_now())
        msg = "School time: paused";
    else if (!sv.sleeping)
        msg = menu_label[sel];
    if (msg) {
        int w = gfx_text_w(msg) + 10;
        gfx_panel((WG_W - w) / 2, 24, w, 14, col_cream);
        gfx_text_c(WG_W / 2, 28, msg, col_brown);
    }
    /* needs */
    gfx_panel(2, 104, WG_W - 4, 34, col_cream);
    for (int i = 0; i < N_COUNT; i++) {
        int x = 5 + i * 30;
        gfx_icon(need_icon[i], x + 6, 106);
        gfx_bar(x, 125, 26, 7, sv.need[i], NEED_MAX, gfx_rgb(need_col[i]));
    }
    /* actions */
    gfx_panel(2, 141, WG_W - 4, 18, col_cream);
    for (int i = 0; i < 5; i++) {
        int x = 6 + i * 24;
        if (i == sel && !sv.sleeping)
            gfx_rrect(x - 3, 142, 22, 16, 3, gfx_rgb(0xfbc78a));
        gfx_icon(menu_icon[i], x, 142);
    }
}

static void draw_main(int sel)
{
    draw_main_nu(sel);
    gfx_update();
}

static void anim_frames(int n, int face, int icon, int variant)
{
    (void)variant;
    for (int f = 0; f < n; f++) {
        set_face(face, HZ);
        draw_main_nu(0);
        if (icon >= 0) {
            int y = 30 + f * 4;
            gfx_icon(icon, WG_W / 2 - 8, y > 60 ? 60 : y);
            gfx_update();
        }
        wg_key(HZ / 6);
    }
}

static const char *const food_name[N_FOOD] = { "Berry", "Acorn cake", "Honey" };
static const int food_icon[N_FOOD] = { IC_APPLE, IC_ACORN, IC_JAR };

static void do_feed(void)
{
    struct li it[N_FOOD];
    for (int i = 0; i < N_FOOD; i++) {
        rb->strlcpy(it[i].text, food_name[i], sizeof(it[i].text));
        if (i == FOOD_BERRY)
            rb->strlcpy(it[i].right, "free", sizeof(it[i].right));
        else
            rb->snprintf(it[i].right, sizeof(it[i].right), "x%d", sv.food[i]);
        it[i].icon = food_icon[i];
    }
    int c = run_list("Feed", it, N_FOOD, 22, 0, NULL);
    if (c < 0)
        return;
    if (c != FOOD_BERRY && !sv.food[c]) {
        set_note("None left: try the shop");
        return;
    }
    if (sv.need[N_HUNGER] > 940) {
        set_note("Not hungry!");
        return;
    }
    if (c != FOOD_BERRY)
        sv.food[c]--;
    anim_frames(10, FACE_EAT, food_icon[c], 0);
    pet_add(N_HUNGER, c == FOOD_BERRY ? 250 : c == FOOD_CAKE ? 500 : 300);
    if (c == FOOD_CAKE) pet_add(N_HAPPY, 50);
    if (c == FOOD_HONEY) pet_add(N_HAPPY, 200);
    set_face(FACE_HAPPY, 2 * HZ);
    set_note("Yum!");
}

static void do_play(void)
{
    char a[24], b[24];
    if (sv.need[N_ENERGY] < 100) {
        set_note("Too tired to play");
        return;
    }
    int score = minigame_run();
    int coins = score ? score / 2 + 1 : 0;
    if (coins > 25)
        coins = 25;
    if (score > (int)sv.best_score)
        sv.best_score = score;
    sv.coins = sv.coins + coins > 999 ? 999 : sv.coins + coins;
    pet_add(N_HAPPY, score * 20 > 500 ? 500 : score * 20);
    pet_add(N_ENERGY, -100);
    pet_add(N_CLEAN, -40);
    pet_add(N_HUNGER, -40);
    set_face(score ? FACE_HAPPY : FACE_NEUTRAL, 3 * HZ);
    draw_main(1);
    rb->snprintf(a, sizeof(a), "Score %d  +%d coins", score, coins);
    rb->snprintf(b, sizeof(b), "Best %d", (int)sv.best_score);
    wg_message(a, b, 3 * HZ);
    pet_save();
}

static void do_wash(void)
{
    int need = 10, done = 0;
    while (done < need) {
        set_note("Scrub Left/Right");
        draw_main_nu(3);
        int x0 = (WG_W - stage_size[pet_stage()]) / 2;
        for (int i = 0; i < done + 2; i++) {
            int bx = x0 + (i * 23) % (stage_size[pet_stage()] - 4) + 2;
            int by = 100 - stage_size[pet_stage()] + (i * 17) % (stage_size[pet_stage()] - 6);
            gfx_rrect(bx, by, 7, 7, 3, col_white);
            gfx_rect(bx + 2, by + 1, 2, 1, col_sky);
        }
        gfx_update();
        int k = wg_key(HZ / 8);
        static int last;
        if ((k == K_LEFT && last != K_LEFT) || (k == K_RIGHT && last != K_RIGHT)) {
            done++;
            last = k;
            set_face(FACE_HAPPY, HZ / 2);
        } else if (k == K_BACK) {
            return;
        }
    }
    pet_add(N_CLEAN, NEED_MAX);
    pet_add(N_HAPPY, 60);
    set_face(FACE_HAPPY, 2 * HZ);
    set_note("Squeaky clean!");
}

/* ------------------------------------------------------------------ dress / shop */

static void dress(void)
{
    int row = 0;
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Wardrobe", col_cream);
        preview_pet(32, 24, 64, sv.species, sv.variant, sv.outfit, sv.acc, FACE_HAPPY);
        gfx_panel(2, 104, WG_W - 4, 36, col_cream);
        for (int r = 0; r < 2; r++) {
            int y = 108 + r * 15;
            if (r == row)
                gfx_rrect(4, y - 1, WG_W - 8, 14, 2, gfx_rgb(0xfbc78a));
            gfx_text(8, y + 3, r ? "Extra" : "Outfit", col_brown);
            gfx_text(52, y + 3, "<", col_brown);
            gfx_text(62, y + 3, r ? acc_name[sv.acc] : outfit_name[sv.outfit], col_brown);
            gfx_text(WG_W - 12, y + 3, ">", col_brown);
        }
        gfx_text_c(WG_W / 2, 146, "Buy more in the shop", col_cream);
        gfx_update();
        int k = wg_key(HZ / 5);
        uint8_t *v = row ? &sv.acc : &sv.outfit;
        uint8_t own = row ? sv.owned_acc : sv.owned_outfit;
        if (k == K_UP || k == K_DOWN) row ^= 1;
        if (k == K_LEFT || k == K_RIGHT) {
            int d = k == K_RIGHT ? 1 : 3;
            int n = *v;
            do n = (n + d) % 4; while (!(own & (1 << n)));
            *v = n;
        }
        if (k == K_BACK || k == K_OK)
            return;
    }
}

enum { SH_CAKE, SH_HONEY, SH_O1, SH_O2, SH_O3, SH_A1, SH_A2, SH_A3, SH_N };
static const int shop_price[SH_N] = { 4, 8, 25, 35, 45, 20, 30, 40 };
static int shop_preview_o, shop_preview_a;

static void shop_extra(int sel)
{
    int o = sv.outfit, a = sv.acc;
    if (sel >= SH_O1 && sel <= SH_O3) o = sel - SH_O1 + 1;
    if (sel >= SH_A1) a = sel - SH_A1 + 1;
    shop_preview_o = o;
    shop_preview_a = a;
    preview_pet(40, 20, 48, sv.species, sv.variant, o, a, FACE_HAPPY);
    char b[16];
    rb->snprintf(b, sizeof(b), "%d", sv.coins);
    gfx_icon(IC_COIN, 98, 3);
    gfx_text(114 - (gfx_text_w(b) > 12 ? gfx_text_w(b) - 12 : 0), 6, b, col_cream);
}

static void shop(void)
{
    struct li it[SH_N];
    int sel = 0;
    for (;;) {
        for (int i = 0; i < SH_N; i++) {
            bool owned = false;
            it[i].icon = -1;
            if (i < SH_O1) {
                rb->snprintf(it[i].text, sizeof(it[i].text), "%s x%d", food_name[i + 1], sv.food[i + 1]);
                it[i].icon = food_icon[i + 1];
            } else if (i < SH_A1) {
                rb->snprintf(it[i].text, sizeof(it[i].text), "%s", outfit_name[i - SH_O1 + 1]);
                owned = sv.owned_outfit & (1 << (i - SH_O1 + 1));
            } else {
                rb->snprintf(it[i].text, sizeof(it[i].text), "%s", acc_name[i - SH_A1 + 1]);
                owned = sv.owned_acc & (1 << (i - SH_A1 + 1));
            }
            if (owned)
                rb->strlcpy(it[i].right, "owned", sizeof(it[i].right));
            else
                rb->snprintf(it[i].right, sizeof(it[i].right), "%dc", shop_price[i]);
        }
        sel = run_list("Shop", it, SH_N, 74, sel, shop_extra);
        if (sel < 0)
            return;
        bool owned = (sel >= SH_O1 && sel < SH_A1 && (sv.owned_outfit & (1 << (sel - SH_O1 + 1))))
                  || (sel >= SH_A1 && (sv.owned_acc & (1 << (sel - SH_A1 + 1))));
        if (owned) {
            if (sel < SH_A1) sv.outfit = sel - SH_O1 + 1; else sv.acc = sel - SH_A1 + 1;
            wg_message("Now wearing it!", NULL, HZ);
        } else if (sv.coins < shop_price[sel]) {
            wg_message("Not enough coins", "Play to earn more", 2 * HZ);
        } else {
            sv.coins -= shop_price[sel];
            if (sel < SH_O1) {
                if (sv.food[sel + 1] < 99) sv.food[sel + 1]++;
                wg_message("Bought!", NULL, HZ);
            } else if (sel < SH_A1) {
                sv.owned_outfit |= 1 << (sel - SH_O1 + 1);
                sv.outfit = sel - SH_O1 + 1;
                wg_message("Bought! Wearing it", NULL, HZ);
            } else {
                sv.owned_acc |= 1 << (sel - SH_A1 + 1);
                sv.acc = sel - SH_A1 + 1;
                wg_message("Bought! Wearing it", NULL, HZ);
            }
            pet_save();
        }
    }
}

/* ------------------------------------------------------------------ settings / info */

static void school_settings(void)
{
    int row = 0;
    for (;;) {
        char b[24];
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "School hours", col_cream);
        gfx_panel(2, 24, WG_W - 4, 84, col_cream);
        for (int r = 0; r < 3; r++) {
            int y = 30 + r * 20;
            if (r == row)
                gfx_rrect(4, y - 2, WG_W - 8, 18, 2, gfx_rgb(0xfbc78a));
            if (r == 0) {
                gfx_text(8, y + 4, "Pause at school", col_brown);
                gfx_text(WG_W - 8 - gfx_text_w(sv.school_on ? "On" : "Off"), y + 4,
                         sv.school_on ? "On" : "Off", col_brown);
            } else {
                rb->snprintf(b, sizeof(b), "%02d:00", r == 1 ? sv.school_from : sv.school_to);
                gfx_text(8, y + 4, r == 1 ? "From" : "Until", col_brown);
                gfx_text(WG_W - 8 - gfx_text_w(b), y + 4, b, col_brown);
            }
        }
        gfx_text_c(WG_W / 2, 92, "Mon-Fri only", col_brown);
        gfx_text_c(WG_W / 2, 114, "Needs freeze in", col_cream);
        gfx_text_c(WG_W / 2, 124, "these hours.", col_cream);
        gfx_text_c(WG_W / 2, 146, "Back to finish", col_cream);
        gfx_update();
        int k = wg_key(HZ / 5);
        int d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (k == K_UP) row = (row + 2) % 3;
        if (k == K_DOWN || (k == K_OK && row < 2)) row = (row + 1) % 3;
        if (d) {
            if (row == 0) sv.school_on ^= 1;
            else if (row == 1) sv.school_from = (sv.school_from + 24 + d) % 24;
            else sv.school_to = (sv.school_to + 24 + d) % 24;
        }
        if (k == K_BACK || (k == K_OK && row == 2)) {
            pet_save();
            return;
        }
    }
}

static void info(void)
{
    char b[32];
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, sv.name, col_cream);
        preview_pet(40, 24, 48, sv.species, sv.variant, sv.outfit, sv.acc, pet_mood());
        gfx_panel(2, 86, WG_W - 4, 60, col_cream);
        rb->snprintf(b, sizeof(b), "%s the %s", stage_name[pet_stage()], species_name[sv.species]);
        gfx_text_c(WG_W / 2, 92, b, col_brown);
        rb->snprintf(b, sizeof(b), "Age: %dd %dh", (int)(sv.age_min / 1440), (int)(sv.age_min / 60 % 24));
        gfx_text_c(WG_W / 2, 105, b, col_brown);
        rb->snprintf(b, sizeof(b), "Coins: %d", sv.coins);
        gfx_text_c(WG_W / 2, 118, b, col_brown);
        rb->snprintf(b, sizeof(b), "Best catch: %d", (int)sv.best_score);
        gfx_text_c(WG_W / 2, 131, b, col_brown);
        gfx_update();
        int k = wg_key(HZ / 2);
        if (k == K_BACK || k == K_OK)
            return;
    }
}

static bool confirm(const char *l1, const char *l2)
{
    bool yes = false;
    for (;;) {
        gfx_panel(8, 50, WG_W - 16, 62, col_cream);
        gfx_text_c(WG_W / 2, 56, l1, col_brown);
        gfx_text_c(WG_W / 2, 56 + font_h + 2, l2, col_brown);
        for (int i = 0; i < 2; i++) {
            bool on = (i == 1) == yes;
            gfx_rrect(22 + i * 46, 88, 38, 16, 3, on ? col_orange : col_shadow);
            gfx_text_c(41 + i * 46, 92, i ? "Yes" : "No", on ? col_cream : col_brown);
        }
        gfx_update();
        switch (wg_key(HZ / 5)) {
        case K_LEFT: yes = false; break;
        case K_RIGHT: yes = true; break;
        case K_OK: return yes;
        case K_BACK: return false;
        }
    }
}

/* returns true when the player wants to switch off */
static bool more_menu(void)
{
    struct li it[6];
    static const char *const txt[6] = { "Wardrobe", "Shop", "School hours", "About pet", "New pet", "Sleep / Off" };
    static const int ic[6] = { IC_HEART, IC_BAG, IC_MOON, IC_STAR, IC_ACORN, IC_MOON };
    for (int i = 0; i < 6; i++) {
        rb->strlcpy(it[i].text, txt[i], sizeof(it[i].text));
        it[i].right[0] = 0;
        it[i].icon = ic[i];
    }
    int sel = 0;
    for (;;) {
        sel = run_list("More", it, 6, 22, sel, NULL);
        switch (sel) {
        case 0: dress(); break;
        case 1: shop(); break;
        case 2: school_settings(); break;
        case 3: info(); break;
        case 4:
            gfx_scene(false);
            if (confirm("Start a new pet?", "The old one goes")) {
                new_game();
                return false;
            }
            break;
        case 5: return true;
        default: return false;
        }
    }
}

/* ------------------------------------------------------------------ main loop */

static void goodnight(void)
{
    pet_save();
    gfx_scene(true);
    gfx_pet((WG_W - 48) / 2, 52, 48, sv.species, sv.variant, sv.outfit, sv.acc, FACE_SLEEP, pet_stage() == ST_EGG);
    gfx_text_c(WG_W / 2, 118, "Goodnight!", col_cream);
    gfx_update();
    rb->sleep(HZ);
}

static void play_loop(void)
{
    int sel = 0, last_stage = pet_stage();
    for (;;) {
        int st = pet_stage();
        if (st != last_stage) {
            if (last_stage == ST_EGG) {
                set_face(FACE_HAPPY, 4 * HZ);
                draw_main(sel);
                wg_message("It hatched!", sv.name, 3 * HZ);
            } else {
                set_face(FACE_HAPPY, 4 * HZ);
                set_note("Grew up!");
            }
            last_stage = st;
        }
        draw_main(sel);
        int k = wg_key(sv.sleeping ? HZ : HZ / 8);
        if (sv.sleeping) {
            if (k == K_OK || k == K_UP || k == K_DOWN) {
                sv.sleeping = 0;
                set_note("Good morning!");
            } else if (k == K_MENU && more_menu()) {
                return;
            }
            continue;
        }
        switch (k) {
        case K_LEFT: sel = (sel + 4) % 5; break;
        case K_RIGHT: sel = (sel + 1) % 5; break;
        case K_MENU: if (more_menu()) return; break;
        case K_OK:
            if (sel == 4) {
                if (more_menu())
                    return;
            } else if (st == ST_EGG) {
                set_note("Still an egg...");
            } else if (sel == 0) {
                do_feed();
            } else if (sel == 1) {
                do_play();
            } else if (sel == 2) {
                if (sv.need[N_ENERGY] > 900) {
                    set_note("Not sleepy yet");
                } else {
                    sv.sleeping = 1;
                    pet_save();
                }
            } else {
                do_wash();
            }
            break;
        }
    }
}

enum plugin_status plugin_start(const void *param)
{
    (void)param;
    gfx_init();
    rb->srand(*rb->current_tick);
    last_autosave = *rb->current_tick;
    bool have = pet_load();
    if (have)
        pet_catch_up();
    title_screen(!have);
    if (!have) {
        new_game();
    }
    rb->button_clear_queue();
    play_loop();
    goodnight();
    return PLUGIN_OK;
}
