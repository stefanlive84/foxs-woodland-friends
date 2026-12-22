/* Fox's Woodland Friends: a virtual pet for the YP3. Entry point, screens, input.
 *
 * The firmware launches this at boot and powers off when it exits, so there
 * is no "Quit": leaving means "Sleep/Off", which saves and returns. */
#include "woodland.h"

/* ------------------------------------------------------------------ input */

static long last_autosave, next_tools;
static int held_mask;
static bool in_tools, want_usb;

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
    music_poll();
    if (!in_tools && TIME_AFTER(*rb->current_tick, next_tools)) {
        in_tools = true;                          /* the tools may draw and wait: no re-entry */
        next_tools = *rb->current_tick + HZ / 4;
        woodland_tools_tick();
        if (woodland_tools_keep_awake())
            rb->reset_poweroff_timer();           /* an alarm or timer must not be switched off by idling */
        in_tools = false;
    }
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

static const char *const default_name[NSPECIES] = { "Rusty", "Bramble", "Hoot", "Clover", "Fern", "Nutmeg",
                                                    "Stripe", "Pip", "Honey", "Button" };
static const char *const slot_name[N_SLOTS] = { "Outfit", "Neck", "Head", "Face", "Held", "Hang", "Floor" };
const char *wg_default_name(int sp) { return default_name[sp < NSPECIES ? sp : 0]; }
static const char *const mark_name[4] = { "None", "Spots", "Stripes", "Patch" };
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

static void draw_list_frame(const char *title, bool night)
{
    gfx_scene(night);
    gfx_panel(2, 2, WG_W - 4, 16, col_orange);
    gfx_text_c(WG_W / 2, 6, title, col_cream);
}

/* Generic list with a "< Back" row after the items (left_is_back: Left leaves too).
 * extra() paints a preview between the title and the list. Returns the chosen
 * item, or -1 for back. */
int run_list(const char *title, struct li *it, int n, int top, int sel, int rowh,
             void (*extra)(int sel), bool left_is_back)
{
    int rows = left_is_back ? n + 1 : n;
    int vis = (WG_H - top - 4) / rowh, first = 0;
    if (vis > rows)
        vis = rows;
    for (;;) {
        draw_list_frame(title, false);
        if (extra)
            extra(sel < n ? sel : n - 1);
        if (sel < first) first = sel;
        if (sel >= first + vis) first = sel - vis + 1;
        gfx_panel(2, top, WG_W - 4, vis * rowh + 3, col_cream);
        for (int i = 0; i < vis; i++) {
            int y = top + 2 + i * rowh, k = first + i, ty = y + (rowh - font_h) / 2;
            if (k == sel)
                gfx_rrect(4, y, WG_W - 8, rowh - 1, 2, col_sel);
            if (k == n) {
                gfx_text(8, ty, "< Back", col_brown);
                continue;
            }
            int x = 8;
            bool lk = it[k].icon == LI_LOCK;
            fb_data tc = lk ? col_grey : col_brown;
            if (it[k].icon >= 0) {
                gfx_icon(it[k].icon, 7, y + (rowh - 16) / 2);
                x = 26;
            }
            if (lk) {                             /* a small padlock */
                int ly = y + (rowh - 9) / 2;
                gfx_rect(9, ly, 5, 1, col_grey);
                gfx_rect(8, ly + 1, 1, 3, col_grey);
                gfx_rect(14, ly + 1, 1, 3, col_grey);
                gfx_rrect(7, ly + 3, 9, 6, 1, col_orange);
                gfx_rect(11, ly + 5, 1, 2, col_brown);
                x = 20;
            }
            gfx_text(x, ty, it[k].text, tc);
            if (it[k].right[0])
                gfx_text(WG_W - 8 - gfx_text_w(it[k].right), ty, it[k].right, tc);
        }
        if (first > 0)
            gfx_text(WG_W - 12, top + 2, "^", col_brown);
        if (first + vis < rows)
            gfx_text(WG_W - 12, top + vis * rowh - 6, "v", col_brown);
        gfx_update();
        switch (wg_key(HZ / 5)) {
        case K_UP: sel = (sel + rows - 1) % rows; break;
        case K_DOWN: sel = (sel + 1) % rows; break;
        case K_OK: return sel >= n ? -1 : sel;
        case K_LEFT: if (left_is_back) return -1; break;
        case K_BACK: if (left_is_back) return -1; break;
        }
    }
}

/* ------------------------------------------------------------------ new game */

static void preview_pet(int x, int y, int size, const struct look *l, int face)
{
    gfx_rrect(x - 4, y + size - 3, size + 8, 8, 3, gfx_rgb(0x5a9a4a));    /* a patch of grass */
    gfx_pet(x, y, size, l, face, false);
}

static void species_extra(int sel)
{
    struct look l;
    rb->memset(&l, 0, sizeof(l));
    l.species = sel;
    l.eye = 1;
    preview_pet(40, 21, 48, &l, FACE_HAPPY);
    gfx_panel(6, 72, WG_W - 12, 14, col_cream);
    gfx_text_c(WG_W / 2, 76, wg_sp_desc[sel], col_brown);
}

static int screen_species(int sel)
{
    struct li it[NSPECIES];
    for (int i = 0; i < NSPECIES; i++) {
        rb->strlcpy(it[i].text, wg_sp_name[i], sizeof(it[i].text));
        it[i].right[0] = 0;
        it[i].icon = -1;
    }
    return run_list("Choose a friend", it, NSPECIES, 90, sel, 12, species_extra, false);
}

/* next design number (0 = the animal) among those that exist */
static int design_cycle(int cur, unsigned mask, int d)
{
    for (int step = 0; step <= N_DESIGNS; step++) {
        cur = (cur + d + N_DESIGNS + 1) % (N_DESIGNS + 1);
        if (cur == 0 || (mask & (1u << (cur - 1))))
            return cur;
    }
    return 0;
}

static const char *design_label(int n, char *b, size_t len)
{
    if (!n)
        return "Animal";
    rb->snprintf(b, len, "My design %d", n);
    return b;
}

/* returns true for "Next", false for "Back" */
static bool screen_customise(struct look *l, int page)
{
    int row = 0;
    const int nrows = 7;                      /* page 0: look, colour, eyes, marks, style, next, back */
    unsigned dm = gfx_designs_present();
    for (;;) {
        char b[24];
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, page == 0 ? "Make it yours" : "Get dressed", col_cream);
        preview_pet(40, 21, 48, l, FACE_HAPPY);
        const int rh = 11;
        gfx_panel(2, 76, WG_W - 4, nrows * rh + 4, col_cream);
        for (int r = 0; r < nrows; r++) {
            int y = 78 + r * rh, ty = y + (rh - font_h) / 2;
            if (r == row)
                gfx_rrect(4, y, WG_W - 8, rh - 1, 2, col_sel);
            if (r == nrows - 2) { gfx_text_c(WG_W / 2, ty, "Next >", col_brown); continue; }
            if (r == nrows - 1) { gfx_text(8, ty, "< Back", col_brown); continue; }
            if (page == 0) {
                if (r == 0) {
                    gfx_text(6, ty, "Look", col_brown);
                    gfx_text(44, ty, "<", col_brown);
                    gfx_text(54, ty, design_label(l->design, b, sizeof(b)), col_brown);
                    gfx_text(WG_W - 12, ty, ">", col_brown);
                    continue;
                }
                if (r == 1) {
                    gfx_text(6, ty, "Colour", col_brown);
                    for (int k = 0; k < N_PALETTES; k++)
                        gfx_swatch(42 + k * 10, y + (k == l->variant ? -1 : 0) + 1, l->species, k);
                    gfx_rect(42 + l->variant * 10, y + 11, 10, 1, col_orange);
                    continue;
                }
                gfx_text(6, ty, r == 2 ? "Eyes" : r == 3 ? "Marks" : wg_sp_style[l->species], col_brown);
                if (r == 2) {
                    for (int k = 0; k < N_EYES; k++) {
                        gfx_rrect(48 + k * 15, y, 13, rh - 2, 2, k == l->eye ? col_brown : col_shadow);
                        gfx_rrect(49 + k * 15, y + 1, 11, rh - 4, 1, gfx_rgb(wg_eye[k]));
                    }
                    continue;
                }
                const char *s = r == 3 ? mark_name[l->mark] : wg_sp_style_name[l->species][l->style];
                gfx_text(50, ty, "<", col_brown);
                gfx_text(60, ty, s, col_brown);
                gfx_text(WG_W - 12, ty, ">", col_brown);
            } else {
                int w = l->worn[r];
                gfx_text(6, ty, slot_name[r], col_brown);
                rb->snprintf(b, sizeof(b), "%s", w ? items[w - 1].name : "None");
                gfx_text(44, ty, "<", col_brown);
                gfx_text(54, ty, b, col_brown);
                gfx_text(WG_W - 12, ty, ">", col_brown);
            }
        }
        gfx_update();
        int k = wg_key(HZ / 5);
        int d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (k == K_UP) row = (row + nrows - 1) % nrows;
        if (k == K_DOWN) row = (row + 1) % nrows;
        if (k == K_BACK) return false;
        if (d && row < nrows - 2) {
            if (page == 0) {
                if (row == 0) l->design = design_cycle(l->design, dm, d);
                else if (row == 1) l->variant = (l->variant + N_PALETTES + d) % N_PALETTES;
                else if (row == 2) l->eye = (l->eye + N_EYES + d) % N_EYES;
                else if (row == 3) l->mark = (l->mark + 4 + d) % 4;
                else l->style ^= 1;
            } else {
                uint8_t mask[8] = { 0 };
                for (int i = 0; i < N_ITEMS; i++)
                    if (items[i].starter)
                        mask[i >> 3] |= 1 << (i & 7);
                l->worn[row] = slot_cycle(l, row, d, mask);
            }
        }
        if (k == K_OK) {
            if (row == nrows - 2) return true;
            if (row == nrows - 1) return false;
            row++;
        }
    }
}

/* name: 8 letter slots, then Done and Back */
static bool screen_name(const struct look *l, char *name)
{
    static const char set[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const int nset = sizeof(set) - 1;
    int idx[NAME_LEN], cur = 0;
    rb->memset(idx, 0, sizeof(idx));
    for (int i = 0; i < NAME_LEN && default_name[l->species][i]; i++) {
        const char *p = rb->strchr(set, default_name[l->species][i]);
        idx[i] = p ? (int)(p - set) : 0;
    }
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Name your friend", col_cream);
        preview_pet(40, 24, 48, l, FACE_HAPPY);
        gfx_panel(2, 88, WG_W - 4, 66, col_cream);
        for (int i = 0; i < NAME_LEN; i++) {
            int x = 6 + i * 15;
            gfx_rrect(x, 94, 14, 18, 2, i == cur ? col_orange : col_brown);
            gfx_rrect(x + 1, 95, 12, 16, 1, i == cur ? col_sel : gfx_rgb(0xfffaf0));
            char s[2] = { set[idx[i]], 0 };
            gfx_text(x + 4, 99, s, col_brown);
        }
        gfx_text_c(WG_W / 2, 116, "Up/Down: letter", col_brown);
        for (int i = 0; i < 2; i++) {
            bool on = cur == NAME_LEN + i;
            gfx_rrect(8 + i * 58, 132, 54, 16, 3, on ? col_orange : col_shadow);
            gfx_text_c(35 + i * 58, 136, i ? "< Back" : "Done", on ? col_cream : col_brown);
        }
        gfx_update();
        int k = wg_key(HZ / 5);
        if (k == K_LEFT) cur = (cur + NAME_LEN + 1) % (NAME_LEN + 2);
        else if (k == K_RIGHT) cur = (cur + 1) % (NAME_LEN + 2);
        else if (k == K_BACK) return false;
        else if (cur < NAME_LEN && k == K_UP) idx[cur] = (idx[cur] + 1) % nset;
        else if (cur < NAME_LEN && k == K_DOWN) idx[cur] = (idx[cur] + nset - 1) % nset;
        else if (k == K_UP || k == K_DOWN) cur = cur < NAME_LEN ? NAME_LEN : 0;
        else if (k == K_OK) {
            if (cur == NAME_LEN + 1)
                return false;
            if (cur < NAME_LEN) {
                cur++;
                continue;
            }
            int n;
            for (int i = 0; i < NAME_LEN; i++)
                name[i] = set[idx[i]];
            name[NAME_LEN] = 0;
            while (name[0] == ' ')
                rb->memmove(name, name + 1, NAME_LEN);
            for (n = rb->strlen(name); n > 0 && name[n - 1] == ' '; n--)
                name[n - 1] = 0;
            if (!name[0])
                rb->strlcpy(name, default_name[l->species], NAME_LEN + 1);
            return true;
        }
    }
}

static void new_game(void)
{
    struct look l;
    int sp = 0, step = 0;
    char name[NAME_LEN + 1];
    rb->memset(&l, 0, sizeof(l));
    l.eye = 1;
    for (;;) {
        if (step == 0) {
            sp = screen_species(sp);
            if (l.species != sp) {
                rb->memset(&l, 0, sizeof(l));
                l.species = sp;
                l.eye = 1;
            }
            step = 1;
        } else if (step == 1) {
            step = screen_customise(&l, 0) ? 2 : 0;
        } else if (step == 2) {
            step = screen_customise(&l, 1) ? 3 : 1;
        } else if (screen_name(&l, name)) {
            break;
        } else {
            step = 2;
        }
    }
    music_stop();
    pet_new(&l, name);
    pet_save();
}

static void title_screen(bool wait)
{
    long end = *rb->current_tick + 3 * HZ;
    struct look l;
    rb->memset(&l, 0, sizeof(l));
    if (sv.created)
        l = sv.look;
    else
        l.eye = 1;
    for (;;) {
        gfx_scene(true);
        gfx_logo(0, 10);
        gfx_pet(48, 76, 32, &l, FACE_HAPPY, false);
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

static int cur_face(bool dancing)
{
    long t = *rb->current_tick;
    if (override_face >= 0 && !TIME_AFTER(t, override_until))
        return override_face;
    if (dancing)
        return FACE_HAPPY;
    int f = pet_mood();
    if (f == FACE_NEUTRAL && (t / 10) % 37 == 0)
        return FACE_BLINK;
    return f;
}

#define N_ACTIONS 7
static const int menu_icon[N_ACTIONS] = { IC_APPLE, IC_BALL, IC_MOON, IC_DROP, IC_NOTE, IC_MAP, IC_STAR };
static const char *const menu_label[N_ACTIONS] = { "Feed", "Play", "Sleep", "Wash", "Music", "Explore", "More" };
static const int need_icon[N_COUNT] = { IC_APPLE, IC_HEART, IC_BOLT, IC_DROP };
static const uint32_t need_col[N_COUNT] = { 0xe0605a, 0xf06a9a, 0xe8b02c, 0x4a9ad8 };

/* the pet sprite on the scene, with the bounce, sway and music dance */
static void draw_pet_main(bool dancing)
{
    static const int8_t sway[8] = { 0, 3, 5, 3, 0, -3, -5, -3 };
    int st = pet_stage(), size = stage_size[st], feet = 100;
    long t = *rb->current_tick;
    int dx = 0, dy = 0;
    if (dancing) {
        dx = sway[(t / (HZ / 6)) & 7];
        dy = ((t / (HZ / 6)) & 1) ? -3 : 0;
    } else if (!sv.sleeping) {
        dy = -(int)((t / (HZ / 2)) & 1);
    }
    int x = (WG_W - size) / 2 + dx, y = feet - size + dy;
    if (st == ST_EGG)
        x += ((t / (HZ / 3)) % 4 == 0) ? 2 : ((t / (HZ / 3)) % 4 == 2) ? -2 : 0;
    gfx_rrect(WG_W / 2 - size / 2 - 2, feet - 2, size + 4, 5, 2, sv.sleeping ? gfx_rgb(0x1e4030) : gfx_rgb(0x5aa050));
    gfx_pet(x, y, size, &sv.look, cur_face(dancing), st == ST_EGG);
    if (dancing) {
        int ph = (t / (HZ / 3)) % 4;
        gfx_icon(IC_NOTE, 4 + ph * 6, 70 - ph * 9);
        gfx_icon(IC_NOTE, 100 - ph * 5, 40 + ph * 8);
    }
}

/* battery: 13x8 body + nub, fill by level; green/orange/red, pulses while charging */
static bool batt_charging(void)
{
#if CONFIG_CHARGING >= CHARGING_MONITOR
    return rb->charging_state();
#elif CONFIG_CHARGING
    return rb->charger_inserted();
#else
    return false;
#endif
}

static void draw_battery(int x, int y)
{
    int lv = rb->battery_level();
    if (lv < 0)
        return;
    if (lv > 100)
        lv = 100;
    bool chg = batt_charging();
    if (chg)                                    /* fill grows on a loop while charging */
        lv = lv + ((*rb->current_tick / (HZ / 2)) % 4) * 25 * (100 - lv) / 75;
    if (lv > 100)
        lv = 100;
    fb_data c = lv > 50 ? gfx_rgb(0x3fa34d) : lv > 20 ? gfx_rgb(0xe8962e) : gfx_rgb(0xd83a3a);
    gfx_rect(x, y, 13, 8, col_brown);
    gfx_rect(x + 13, y + 2, 2, 4, col_brown);
    gfx_rect(x + 1, y + 1, 11, 6, col_cream);
    int w = (11 * lv + 50) / 100;
    if (w < 1 && lv > 0)
        w = 1;
    if (w)
        gfx_rect(x + 1, y + 1, w, 6, c);
}

static bool batt_low(void)
{
    int lv = rb->battery_level();
    return lv >= 0 && lv <= 15 && !batt_charging();
}

static void draw_main_nu(int sel)
{
    char buf[40];
    int st = pet_stage();
    bool playing = music_playing(), dancing = playing && !sv.sleeping && st != ST_EGG;
    gfx_scene(sv.sleeping);
    gfx_room(sv.look.worn[SL_HANG], sv.look.worn[SL_FLOOR]);
    gfx_panel(2, 2, WG_W - 4, 18, col_cream);
    gfx_text(8, 7, sv.name, col_brown);
    rb->snprintf(buf, sizeof(buf), "%d", sv.coins);
    int coin_x = WG_W - 10 - gfx_text_w(buf) - 14;
    int batt_x = coin_x - 18;                   /* battery sits left of the coins */
    int stage_x = 8 + gfx_text_w(sv.name) + 6;
    if (!playing && stage_x + gfx_text_w(stage_name[st]) < batt_x - 2)
        gfx_text(stage_x, 7, stage_name[st], col_orange);
    gfx_text(WG_W - 8 - gfx_text_w(buf), 7, buf, col_brown);
    gfx_icon(IC_COIN, coin_x, 3);
    draw_battery(batt_x, 7);
    if (playing)
        gfx_icon(IC_NOTE, batt_x - 18, 3);
    draw_pet_main(dancing);
    if (sv.sleeping) {
        int ph = (*rb->current_tick / HZ) % 3;
        gfx_text(84 + ph * 6, 40 - ph * 6, "z", col_cream);
        gfx_text(96 + ph * 3, 34 - ph * 4, "Z", col_cream);
    }
    const char *msg = NULL;
    if (*note && !TIME_AFTER(*rb->current_tick, note_until))
        msg = note;
    else if (batt_low())
        msg = "Low battery: charge me!";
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
    gfx_panel(2, 104, WG_W - 4, 34, col_cream);
    for (int i = 0; i < N_COUNT; i++) {
        int x = 5 + i * 30;
        gfx_icon(need_icon[i], x + 6, 106);
        gfx_bar(x, 125, 26, 7, sv.need[i], NEED_MAX, gfx_rgb(need_col[i]));
    }
    gfx_panel(2, 141, WG_W - 4, 18, col_cream);
    for (int i = 0; i < N_ACTIONS; i++) {
        int x = 5 + i * 17;
        if (i == sel && !sv.sleeping)
            gfx_rrect(x - 1, 142, 18, 16, 3, col_sel);
        gfx_icon(menu_icon[i], x, 142);
    }
}

static void draw_main(int sel)
{
    draw_main_nu(sel);
    gfx_update();
}

static void anim_frames(int n, int face, int icon)
{
    for (int f = 0; f < n; f++) {
        set_face(face, HZ);
        draw_main_nu(0);
        if (icon >= 0) {
            int y = 30 + f * 4;
            gfx_icon(icon, WG_W / 2 - 8, y > 60 ? 60 : y);
        }
        gfx_update();
        wg_key(HZ / 6);
    }
}

static void do_feed(void)
{
    struct li it[N_FOOD];
    int idx[N_FOOD], n = 0;
    for (int i = 0; i < N_FOOD; i++) {
        if (!food_open(i))
            continue;
        rb->strlcpy(it[n].text, foods[i].name, sizeof(it[n].text));
        if (i == FOOD_BERRY)
            rb->strlcpy(it[n].right, "free", sizeof(it[n].right));
        else
            rb->snprintf(it[n].right, sizeof(it[n].right), "x%d", sv.food[i]);
        it[n].icon = foods[i].icon;
        idx[n++] = i;
    }
    int c = run_list("Feed", it, n, 22, 0, 18, NULL, true);
    if (c < 0)
        return;
    c = idx[c];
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
    anim_frames(10, FACE_EAT, foods[c].icon);
    pet_add(N_HUNGER, foods[c].hunger);
    if (foods[c].happy)
        pet_add(N_HAPPY, foods[c].happy);
    if (sv.feeds < 65535)
        sv.feeds++;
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
    wg_add_coins(coins);
    if (sv.plays < 65535)
        sv.plays++;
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
    int need = 10, done = 0, last = 0;
    int size = stage_size[pet_stage()];
    while (done < need) {
        set_note("Scrub L/R, Up stops");
        draw_main_nu(3);
        int x0 = (WG_W - size) / 2;
        for (int i = 0; i < done + 2; i++) {
            int bx = x0 + (i * 23) % (size - 4) + 2;
            int by = 100 - size + (i * 17) % (size - 6);
            gfx_rrect(bx, by, 7, 7, 3, col_white);
            gfx_rect(bx + 2, by + 1, 2, 1, col_sky);
        }
        gfx_update();
        int k = wg_key(HZ / 8);
        if ((k == K_LEFT && last != K_LEFT) || (k == K_RIGHT && last != K_RIGHT)) {
            done++;
            last = k;
            set_face(FACE_HAPPY, HZ / 2);
        } else if (k == K_UP || k == K_BACK) {
            return;
        }
    }
    pet_add(N_CLEAN, NEED_MAX);
    pet_add(N_HAPPY, 60);
    if (sv.washes < 65535)
        sv.washes++;
    set_face(FACE_HAPPY, 2 * HZ);
    set_note("Squeaky clean!");
}

/* ------------------------------------------------------------------ wardrobe / shop */

static void wardrobe(void)
{
    int row = 0;
    const int nrows = N_SLOTS + 2;            /* look, the seven slots, back */
    unsigned dm = gfx_designs_present();
    for (;;) {
        char b[24];
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 14, col_orange);
        gfx_text_c(WG_W / 2, 5, "Wardrobe", col_cream);
        preview_pet(46, 19, 36, &sv.look, FACE_HAPPY);
        gfx_panel(2, 62, WG_W - 4, nrows * 10 + 4, col_cream);
        for (int r = 0; r < nrows; r++) {
            int y = 64 + r * 10, ty = y + 1;
            if (r == row)
                gfx_rrect(4, y, WG_W - 8, 9, 2, col_sel);
            if (r == nrows - 1) {
                gfx_text(8, ty, "< Back", col_brown);
                continue;
            }
            int w = r ? sv.look.worn[r - 1] : 0;
            gfx_text(8, ty, r ? slot_name[r - 1] : "Look", col_brown);
            gfx_text(36, ty, "<", col_brown);
            gfx_text(44, ty, r ? (w ? items[w - 1].name : "None") : design_label(sv.look.design, b, sizeof(b)), col_brown);
            gfx_text(WG_W - 12, ty, ">", col_brown);
        }
        gfx_update();
        int k = wg_key(HZ / 5);
        if (k == K_UP) row = (row + nrows - 1) % nrows;
        if (k == K_DOWN) row = (row + 1) % nrows;
        if ((k == K_LEFT || k == K_RIGHT) && row < nrows - 1) {
            if (row == 0)
                sv.look.design = design_cycle(sv.look.design, dm, k == K_RIGHT ? 1 : -1);
            else
                sv.look.worn[row - 1] = slot_cycle(&sv.look, row - 1, k == K_RIGHT ? 1 : -1, NULL);
        }
        if (k == K_BACK || (k == K_OK && row == nrows - 1))
            return;
    }
}

/* ---- toast for a new badge */

static void toast_run(int a)
{
    char l3[32] = "", l4[32] = "";
    int n = ach_unlocks(a);
    if (n)
        rb->snprintf(l3, sizeof(l3), n > 1 ? "New items in the shop!" : "New item in the shop!");
    for (int i = 0; i < N_ITEMS; i++)
        if (items[i].ach == a && items[i].price == 0) {
            rb->snprintf(l4, sizeof(l4), "Free gift: %s", items[i].name);
            break;
        }
    if (a == A_ADULT && !l4[0])
        rb->strlcpy(l4, "A new egg: see Pets", sizeof(l4));
    int lines = 3 + (l3[0] != 0) + (l4[0] != 0);
    int h = 10 + lines * (font_h + 3) + 4, y = 52;
    long end = *rb->current_tick + 4 * HZ;
    for (int f = 0; !TIME_AFTER(*rb->current_tick, end); f++) {
        gfx_panel(6, y, WG_W - 12, h, col_cream);
        gfx_rrect(8, y + 2, WG_W - 16, font_h + 5, 3, col_orange);
        gfx_text_c(WG_W / 2, y + 4, "Badge earned:", col_cream);
        int ty = y + 12 + font_h;
        gfx_icon(IC_STAR, 12, ty - 4 + (f & 1));
        gfx_icon(IC_STAR, WG_W - 28, ty - 4 + !(f & 1));
        gfx_text_c(WG_W / 2, ty, achs[a].name, col_orange);
        ty += font_h + 3;
        gfx_text_c(WG_W / 2, ty, achs[a].desc, col_brown);
        if (l3[0]) {
            ty += font_h + 3;
            gfx_text_c(WG_W / 2, ty, l3, col_green);
        }
        if (l4[0]) {
            ty += font_h + 3;
            gfx_text_c(WG_W / 2, ty, l4, col_green);
        }
        gfx_update();
        if (wg_key(HZ / 4) == K_OK && f > 4)
            break;
    }
}

void wg_toasts(void)
{
    int a;
    while ((a = ach_poll()) >= 0)
        toast_run(a);
}

/* ---- badge page */

static int badge_sel;

static void badge_extra(int sel)
{
    char b[32];
    int cur = ach_value(sel), goal = achs[sel].goal, n = ach_unlocks(sel);
    gfx_panel(2, 20, WG_W - 4, 50, col_cream);
    gfx_icon(ach_has(sel) ? IC_STAR : IC_CUP, 6, 24);
    gfx_text(26, 26, achs[sel].name, col_orange);
    gfx_text(8, 38, achs[sel].desc, col_brown);
    if (ach_has(sel))
        rb->strlcpy(b, "Earned!", sizeof(b));
    else
        rb->snprintf(b, sizeof(b), "Progress: %d/%d", cur > goal ? goal : cur, goal);
    gfx_text(8, 48, b, col_brown);
    b[0] = 0;
    for (int i = 0; i < N_ITEMS; i++)
        if (items[i].ach == sel && items[i].price == 0) {
            rb->snprintf(b, sizeof(b), "Gift: %s", items[i].name);
            break;
        }
    if (!b[0] && n)
        rb->snprintf(b, sizeof(b), n > 1 ? "Opens %d shop items" : "Opens a shop item", n);
    gfx_text(8, 58, b, col_brown);
}

static void badges(void)
{
    static struct li it[N_ACH];
    char title[24];
    for (;;) {
        for (int a = 0; a < N_ACH; a++) {
            rb->strlcpy(it[a].text, achs[a].name, sizeof(it[a].text));
            if (ach_has(a)) {
                rb->strlcpy(it[a].right, "done", sizeof(it[a].right));
                it[a].icon = -1;
            } else {
                int cur = ach_value(a);
                rb->snprintf(it[a].right, sizeof(it[a].right), "%d/%d", cur > (int)achs[a].goal ? achs[a].goal : cur, achs[a].goal);
                it[a].icon = LI_LOCK;
            }
        }
        rb->snprintf(title, sizeof(title), "Badges %d/%d", ach_earned(), N_ACH);
        badge_sel = run_list(title, it, N_ACH, 74, badge_sel, 12, badge_extra, true);
        if (badge_sel < 0) {
            badge_sel = 0;
            return;
        }
    }
}

/* ---- shop: a list of categories, then the items of one */

enum { C_FOOD, C_OUTFIT, C_HEAD, C_NECK, C_FACE, C_HELD, C_FLAGS, C_ROOM, N_CATS };
static const char *const cat_name[N_CATS] = { "Food", "Outfits", "Head", "Neck", "Face", "Held", "Flags", "Room" };

static int item_cat(int i)
{
    switch (items[i].slot) {
    case SL_OUTFIT: return C_OUTFIT;
    case SL_HEAD: return C_HEAD;
    case SL_NECK: return C_NECK;
    case SL_FACE: return C_FACE;
    case SL_HELD: return i >= IT_FLAG0 ? C_FLAGS : C_HELD;
    }
    return C_ROOM;
}

/* entries of a category: item index, or -1 - food index */
static int cat_entries(int cat, int *ent)
{
    int n = 0;
    if (cat == C_FOOD) {
        for (int f = 1; f < N_FOOD; f++)
            ent[n++] = -1 - f;
        return n;
    }
    for (int i = 0; i < IT_ISLE_0; i++)           /* island wearables are never sold */
        if (item_cat(i) == cat)
            ent[n++] = i;
    return n;
}

static int shop_cat, shop_ent[24];

static void coin_corner(void)
{
    char b[16];
    rb->snprintf(b, sizeof(b), "%d", sv.coins);
    int w = gfx_text_w(b);
    gfx_icon(IC_COIN, WG_W - 10 - w - 16, 2);
    gfx_text(WG_W - 8 - w, 6, b, col_cream);
}

static void shop_extra(int sel)
{
    struct look l = sv.look;
    int e = shop_ent[sel];
    if (e >= 0)
        l.worn[items[e].slot] = e + 1;
    if (shop_cat == C_ROOM) {                      /* a little stage: the room item behind the pet */
        gfx_room(l.worn[SL_HANG], l.worn[SL_FLOOR]);
        gfx_rrect(WG_W / 2 - 30, 98, 60, 6, 2, gfx_rgb(0x5aa050));
        gfx_pet(40, 52, 48, &l, FACE_HAPPY, false);
    } else {
        preview_pet(46, 19, 36, &l, FACE_HAPPY);
        const char *msg = "";
        char b[32];
        if (e >= 0 && !item_open(e)) {
            rb->snprintf(b, sizeof(b), "Locked: %s", achs[items[e].ach].desc);
            msg = b;
        } else if (e >= 0 && own_has(e)) {
            msg = "Yours";
        } else if (e >= 0) {
            rb->snprintf(b, sizeof(b), "%d coins", items[e].price);
            msg = b;
        } else if (e < 0 && !food_open(-1 - e)) {
            rb->snprintf(b, sizeof(b), "Locked: %s", achs[foods[-1 - e].ach].desc);
            msg = b;
        } else if (e < 0) {
            rb->snprintf(b, sizeof(b), "%d coins, you have %d", foods[-1 - e].price, sv.food[-1 - e]);
            msg = b;
        }
        gfx_panel(4, 57, WG_W - 8, 13, col_cream);
        gfx_text_c(WG_W / 2, 60, msg, col_brown);
    }
    coin_corner();
}

static void shop_items(int cat)
{
    static struct li it[24];
    int sel = 0;
    shop_cat = cat;
    int n = cat_entries(cat, shop_ent);
    for (;;) {
        for (int k = 0; k < n; k++) {
            int e = shop_ent[k];
            it[k].icon = -1;
            if (e < 0) {
                int f = -1 - e;
                rb->strlcpy(it[k].text, foods[f].name, sizeof(it[k].text));
                if (food_open(f))
                    rb->snprintf(it[k].right, sizeof(it[k].right), "%dc", foods[f].price);
                else {
                    rb->strlcpy(it[k].right, achs[foods[f].ach].shortc, sizeof(it[k].right));
                    it[k].icon = LI_LOCK;
                }
            } else {
                rb->strlcpy(it[k].text, items[e].name, sizeof(it[k].text));
                if (own_has(e))
                    rb->strlcpy(it[k].right, sv.look.worn[items[e].slot] == e + 1 ? "worn" : "owned", sizeof(it[k].right));
                else if (item_open(e))
                    rb->snprintf(it[k].right, sizeof(it[k].right), "%dc", items[e].price);
                else {
                    rb->strlcpy(it[k].right, achs[items[e].ach].shortc, sizeof(it[k].right));
                    it[k].icon = LI_LOCK;
                }
            }
        }
        sel = run_list(cat_name[cat], it, n, cat == C_ROOM ? 110 : 74, sel, 12, shop_extra, true);
        if (sel < 0)
            return;
        int e = shop_ent[sel];
        if (e < 0) {
            int f = -1 - e;
            if (!food_open(f)) {
                wg_message("Locked:", achs[foods[f].ach].desc, 2 * HZ);
            } else if (sv.coins < foods[f].price) {
                wg_message("Not enough coins", "Play to earn more", 2 * HZ);
            } else {
                sv.coins -= foods[f].price;
                if (sv.food[f] < 99) sv.food[f]++;
                if (sv.buys < 65535) sv.buys++;
                wg_message("Bought!", NULL, HZ);
                pet_save();
            }
            continue;
        }
        int slot = items[e].slot;
        if (own_has(e)) {
            sv.look.worn[slot] = sv.look.worn[slot] == e + 1 ? 0 : e + 1;
            wg_message(sv.look.worn[slot] ? (slot >= SL_HANG ? "Placed in the room" : "Now wearing it!") : "Taken off", NULL, HZ);
            pet_save();
        } else if (!item_open(e)) {
            wg_message("Locked:", achs[items[e].ach].desc, 2 * HZ);
        } else if (sv.coins < items[e].price) {
            wg_message("Not enough coins", "Play to earn more", 2 * HZ);
        } else {
            sv.coins -= items[e].price;
            own_set(e);
            if (sv.buys < 65535) sv.buys++;
            sv.look.worn[slot] = e + 1;
            wg_message(slot >= SL_HANG ? "Bought! Placed it" : "Bought! Wearing it", NULL, HZ);
            pet_save();
        }
    }
}

static void shop_cat_extra(int sel)
{
    (void)sel;
    coin_corner();
}

static void shop(void)
{
    struct li it[N_CATS];
    int sel = 0, ent[24];
    for (;;) {
        for (int c = 0; c < N_CATS; c++) {
            int n = cat_entries(c, ent), have = 0;
            for (int k = 0; k < n; k++)
                have += ent[k] < 0 ? food_open(-1 - ent[k]) : own_has(ent[k]);
            rb->strlcpy(it[c].text, cat_name[c], sizeof(it[c].text));
            if (c == C_FOOD)
                rb->snprintf(it[c].right, sizeof(it[c].right), "%d open", have);
            else
                rb->snprintf(it[c].right, sizeof(it[c].right), "%d/%d", have, n);
            it[c].icon = -1;
        }
        sel = run_list("Shop", it, N_CATS, 22, sel, 14, shop_cat_extra, true);
        if (sel < 0)
            return;
        shop_items(sel);
    }
}

/* ------------------------------------------------------------------ settings / info / reset */

static void school_settings(void)
{
    int row = 0;
    for (;;) {
        char b[24];
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "School hours", col_cream);
        gfx_panel(2, 24, WG_W - 4, 98, col_cream);
        for (int r = 0; r < 4; r++) {
            int y = 30 + r * 20;
            if (r == row)
                gfx_rrect(4, y - 2, WG_W - 8, 18, 2, col_sel);
            if (r == 3) {
                gfx_text(8, y + 4, "< Back", col_brown);
            } else if (r == 0) {
                gfx_text(8, y + 4, "Pause at school", col_brown);
                gfx_text(WG_W - 8 - gfx_text_w(sv.school_on ? "On" : "Off"), y + 4,
                         sv.school_on ? "On" : "Off", col_brown);
            } else {
                rb->snprintf(b, sizeof(b), "%02d:00", r == 1 ? sv.school_from : sv.school_to);
                gfx_text(8, y + 4, r == 1 ? "From" : "Until", col_brown);
                gfx_text(WG_W - 8 - gfx_text_w(b), y + 4, b, col_brown);
            }
        }
        gfx_text_c(WG_W / 2, 108, "Mon-Fri only", col_brown);
        gfx_text_c(WG_W / 2, 130, "Needs freeze in", col_cream);
        gfx_text_c(WG_W / 2, 140, "these hours.", col_cream);
        gfx_update();
        int k = wg_key(HZ / 5);
        int d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (k == K_UP) row = (row + 3) % 4;
        if (k == K_DOWN || (k == K_OK && row < 3)) row = (row + 1) % 4;
        if (d && row < 3) {
            if (row == 0) sv.school_on ^= 1;
            else if (row == 1) sv.school_from = (sv.school_from + 24 + d) % 24;
            else sv.school_to = (sv.school_to + 24 + d) % 24;
        }
        if (k == K_BACK || (k == K_OK && row == 3)) {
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
        preview_pet(40, 21, 48, &sv.look, pet_mood());
        gfx_panel(2, 80, WG_W - 4, 74, col_cream);
        rb->snprintf(b, sizeof(b), "%s %s", stage_name[pet_stage()], wg_sp_name[sv.look.species]);
        gfx_text_c(WG_W / 2, 86, b, col_brown);
        rb->snprintf(b, sizeof(b), "Age: %dd %dh", (int)(sv.age_min / 1440), (int)(sv.age_min / 60 % 24));
        gfx_text_c(WG_W / 2, 98, b, col_brown);
        rb->snprintf(b, sizeof(b), "Coins: %d", sv.coins);
        gfx_text_c(WG_W / 2, 110, b, col_brown);
        rb->snprintf(b, sizeof(b), "Best catch: %d", (int)sv.best_score);
        gfx_text_c(WG_W / 2, 122, b, col_brown);
        gfx_rrect(34, 136, 60, 14, 3, col_orange);
        gfx_text_c(WG_W / 2, 139, "< Back", col_cream);
        gfx_update();
        int k = wg_key(HZ / 2);
        if (k == K_BACK || k == K_OK || k == K_LEFT)
            return;
    }
}

/* Yes/No box, "No" selected first; Left/Right switch, OK confirms */
static bool confirm(const char *l1, const char *l2, const char *l3)
{
    bool yes = false;
    for (;;) {
        gfx_panel(6, 40, WG_W - 12, 78, col_cream);
        gfx_text_c(WG_W / 2, 46, l1, col_brown);
        gfx_text_c(WG_W / 2, 46 + font_h + 3, l2, col_brown);
        if (l3)
            gfx_text_c(WG_W / 2, 46 + 2 * (font_h + 3), l3, col_brown);
        for (int i = 0; i < 2; i++) {
            bool on = (i == 1) == yes;
            gfx_rrect(20 + i * 46, 94, 38, 16, 3, on ? col_orange : col_shadow);
            gfx_text_c(39 + i * 46, 98, i ? "Yes" : "No", on ? col_cream : col_brown);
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

static bool reset_pet(void)
{
    gfx_scene(false);
    if (!confirm("Reset your pet?", "It will start", "again as an egg"))
        return false;
    gfx_scene(false);
    if (!confirm("Are you sure?", "Your pet will go", "back to the woods"))
        return false;
    new_game();
    return true;
}

/* ---- Pets: up to 8, one active; the others live at half speed */

static const char *const biome_name[6] = { "meadow", "water", "forest", "hills", "beach", "cave" };
static const uint8_t isle_likes[NSPECIES] = ISLE_LIKES;

static void likes_text(int sp, char *b, size_t n)
{
    int k = 0;
    rb->strlcpy(b, "Likes", n);
    for (int i = 0; i < 6; i++)
        if ((isle_likes[sp] >> i & 1) && k++ < 2) {
            rb->strlcat(b, k == 1 ? " " : "/", n);
            rb->strlcat(b, biome_name[i], n);
        }
}

static void pets_screen(void)
{
    int sel = sv.active;
    for (;;) {
        char b[32];
        pet_store_active_pub();
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        rb->snprintf(b, sizeof(b), "Pets %d/%d", sv.n_pets, ISLE_MAX_PETS);
        gfx_text_c(WG_W / 2, 6, b, col_cream);
        for (int i = 0; i < ISLE_MAX_PETS; i++) {
            const struct pet_slot *p = &sv.pets[i];
            int cx = 3 + (i & 3) * 31, cy = 20 + (i >> 2) * 41;
            gfx_panel(cx, cy, 29, 39, i == sel ? col_sel : col_cream);
            if (!p->used) {
                gfx_text_c(cx + 14, cy + 15, "+", col_grey);
                continue;
            }
            gfx_pet(cx + 2, cy + 3, 25, &p->look, FACE_HAPPY, pet_stage_of(p->age_min) == ST_EGG);
            if (i == sv.active)
                gfx_rrect(cx + 5, cy + 34, 19, 3, 1, col_orange);
        }
        gfx_panel(2, 104, WG_W - 4, 38, col_cream);
        const struct pet_slot *p = &sv.pets[sel < ISLE_MAX_PETS ? sel : sv.active];
        if (sel < ISLE_MAX_PETS && p->used) {
            rb->snprintf(b, sizeof(b), "%s %s", stage_name[pet_stage_of(p->age_min)], wg_sp_name[p->look.species]);
            gfx_text_c(WG_W / 2, 108, p->name, col_orange);
            gfx_text_c(WG_W / 2, 119, b, col_brown);
            likes_text(p->look.species, b, sizeof(b));
            gfx_text_c(WG_W / 2, 130, b, col_grey);
        } else if (sel < ISLE_MAX_PETS) {
            gfx_text_c(WG_W / 2, 118, "Eggs come from the isle", col_brown);
        }
        gfx_rrect(34, 145, 60, 13, 3, sel == 8 ? col_orange : col_shadow);
        gfx_text_c(WG_W / 2, 148, "< Back", sel == 8 ? col_cream : col_brown);
        gfx_update();
        int k = wg_key(HZ / 5);
        if (k == K_LEFT) {
            if (sel == 0 || sel == 8) return;
            sel--;
        } else if (k == K_RIGHT) {
            if (sel < 7) sel++;
        } else if (k == K_UP) {
            sel = sel == 8 ? 4 : sel >= 4 ? sel - 4 : sel;
        } else if (k == K_DOWN) {
            sel = sel < 4 ? sel + 4 : 8;
        } else if (k == K_BACK) {
            return;
        } else if (k == K_OK) {
            if (sel == 8)
                return;
            if (!sv.pets[sel].used) {
                wg_message("Empty for now", "Find eggs on the isle", 2 * HZ);
            } else if (sel != sv.active) {
                pet_switch(sel);
                pet_save();
                rb->snprintf(b, sizeof(b), "Playing with %s", sv.name);
                wg_message(b, NULL, 2 * HZ);
            }
        }
    }
}

/* ---- Collection book of island wearables */

#define ISLE_HINT(id, slot, name, r, b, w, hint) hint,
#define ISLE_RAR(id, slot, name, r, b, w, hint) r,
static const char *const isle_hint[ISLE_N] = { ISLE_LIST(ISLE_HINT) };
static const uint8_t isle_rar[ISLE_N] = { ISLE_LIST(ISLE_RAR) };

static void collection_extra(int sel)
{
    bool got = own_has(ISLE_FIRST + sel);
    gfx_panel(2, 20, WG_W - 4, 50, col_cream);
    const struct wg_img *im = &wg_item[ISLE_FIRST + sel];
    gfx_item(ISLE_FIRST + sel, WG_W / 2 - im->w, 24, !got);
    gfx_text_c(WG_W / 2, 52, got ? items[ISLE_FIRST + sel].name : "???", got ? col_orange : col_grey);
    gfx_text_c(WG_W / 2, 61, isle_hint[sel], col_brown);
}

static void collection(void)
{
    static struct li it[ISLE_N];
    char title[24];
    static int sel;
    int got = 0;
    for (int i = 0; i < ISLE_N; i++) {
        bool g = own_has(ISLE_FIRST + i);
        got += g;
        rb->strlcpy(it[i].text, g ? items[ISLE_FIRST + i].name : "???", sizeof(it[i].text));
        rb->strlcpy(it[i].right, isle_rar[i] > 1 ? "Legend" : "Rare", sizeof(it[i].right));
        it[i].icon = g ? -1 : LI_LOCK;
    }
    rb->snprintf(title, sizeof(title), "Collection %d/%d", got, ISLE_N);
    for (;;) {
        sel = run_list(title, it, ISLE_N, 74, sel, 12, collection_extra, true);
        if (sel < 0) {
            sel = 0;
            return;
        }
    }
}

/* 0 = back to the pet, 1 = switch off, 2 = USB got connected in Tools */
static int more_menu(void)
{
    struct li it[11];
    char bd[16];
    static const char *const txt[11] = { "Wardrobe", "Pets", "Shop", "Badges", "Collection", "Arcade", "Tools",
                                         "School hours", "About pet", "Reset pet", "Sleep / Off" };
    static const int ic[11] = { IC_HEART, IC_STAR, IC_BAG, IC_CUP, IC_MAP, IC_BALL, IC_TOOL, IC_MOON, IC_STAR, IC_ACORN, IC_MOON };
    for (int i = 0; i < 11; i++) {
        rb->strlcpy(it[i].text, txt[i], sizeof(it[i].text));
        it[i].right[0] = 0;
        it[i].icon = ic[i];
    }
    int sel = 0;
    for (;;) {
        rb->snprintf(bd, sizeof(bd), "%d/%d", ach_earned(), N_ACH);
        rb->strlcpy(it[3].right, bd, sizeof(it[3].right));
        rb->snprintf(it[1].right, sizeof(it[1].right), "%d/%d", sv.n_pets, ISLE_MAX_PETS);
        sel = run_list("More", it, 11, 22, sel, 18, NULL, true);
        switch (sel) {
        case 0: wardrobe(); pet_save(); break;
        case 1: pets_screen(); break;
        case 2: shop(); break;
        case 3: badges(); break;
        case 4: collection(); break;
        case 5: arcade_run(); break;
        case 6:
            if (woodland_tools_menu() == 1) {
                want_usb = true;
                return 2;
            }
            break;
        case 7: school_settings(); break;
        case 8: info(); break;
        case 9: if (reset_pet()) return 0; break;
        case 10:
            if (!woodland_tools_keep_awake()
                || confirm("An alarm is set.", "Switch off anyway?", "It won't ring."))
                return 1;
            break;
        default: return 0;
        }
    }
}

/* ------------------------------------------------------------------ main loop */

static void goodnight(void)
{
    music_stop();
    pet_save();
    gfx_scene(true);
    gfx_pet((WG_W - 48) / 2, 52, 48, &sv.look, FACE_SLEEP, pet_stage() == ST_EGG);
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
            set_face(FACE_HAPPY, 4 * HZ);
            if (last_stage == ST_EGG) {
                draw_main(sel);
                wg_message("It hatched!", sv.name, 3 * HZ);
            } else {
                set_note("Grew up!");
            }
            last_stage = st;
        }
        int a = ach_poll();
        if (a >= 0) {
            draw_main(sel);
            toast_run(a);
            wg_toasts();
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
        case K_LEFT: sel = (sel + N_ACTIONS - 1) % N_ACTIONS; break;
        case K_RIGHT: sel = (sel + 1) % N_ACTIONS; break;
        case K_MENU: if (more_menu()) return; break;
        case K_OK:
            if (sel == 6) {
                if (more_menu())
                    return;
            } else if (sel == 4) {
                music_room();
            } else if (st == ST_EGG) {
                set_note("Still an egg...");
            } else if (sel == 5) {
                if (sv.need[N_ENERGY] < 300)
                    set_note("Too tired to explore");
                else
                    arcade_explore();
            } else if (sel == 0) {
                do_feed();
            } else if (sel == 1) {
                do_play();
            } else if (sel == 2) {
                if (sv.need[N_ENERGY] > 900) {
                    set_note("Not sleepy yet");
                } else {
                    sv.sleeping = 1;
                    if (sv.sleeps < 65535)
                        sv.sleeps++;
                    pet_save();
                }
            } else {
                do_wash();
            }
            break;
        }
    }
}

#ifdef WOODLAND_SHELL
/* The game is linked into the firmware core (so the audio codecs keep the shared
 * arena), not loaded as a plugin: it talks to the core through its API table. */
const struct plugin_api *rb;
enum plugin_status plugin_start(const void *param);

int woodland_main(void)
{
    rb = plugin_get_api();
    return plugin_start(NULL);
}
#endif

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
    if (!have)
        new_game();
    rb->button_clear_queue();
    play_loop();
    if (want_usb) {                           /* Tools saw USB connect: let the core run it, then re-enter */
        want_usb = false;
        pet_save();
        return PLUGIN_USB_CONNECTED;
    }
    goodnight();
    return PLUGIN_OK;
}
