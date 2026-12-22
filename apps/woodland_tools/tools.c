/* Fox's Woodland Friends: Tools suite. Shared plumbing: storage, input, alerts,
 * the Tools menu and the three entry points the pet game calls.
 *
 * Alarms and reminders only fire while the player is switched on (this device
 * has no RTC wake alarm), so while one is armed we hold off the idle power-off
 * and dim the backlight instead. */
#include "tools_int.h"

struct t_tools wt;                       /* ~2.9 KB, the biggest thing here */

static bool loaded, usb_hit, in_menu, in_alert, in_tick, dimmed;
const char *const wt_dayname[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

/* ------------------------------------------------------------------ time */

uint32_t wt_now(void) { return rtc_now(); }

uint32_t wt_now_any(void)
{
    uint32_t t = rtc_now();
    return t ? t : (uint32_t)(*rb->current_tick / HZ) + 1;
}

void wt_fmt_time(char *b, size_t n, int m)
{
    int h = m / 60, mi = m % 60;
    if (wt.h24)
        rb->snprintf(b, n, "%02d:%02d", h, mi);
    else
        rb->snprintf(b, n, "%d:%02d%c", h % 12 ? h % 12 : 12, mi, h < 12 ? 'a' : 'p');
}

/* ------------------------------------------------------------------ storage */

static uint32_t crc_of(const struct t_tools *t)
{
    const uint8_t *p = (const uint8_t *)t;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < sizeof(*t) - 4; i++) {
        a = (a + p[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

static void defaults(void)
{
    rb->memset(&wt, 0, sizeof(wt));
    wt.h24 = 1; wt.vol = 2; wt.dim = 1;
    for (int i = 0; i < N_ALARMS; i++) {
        wt.alarm[i].h = 7; wt.alarm[i].m = 0; wt.alarm[i].days = 0x3e;   /* Mon-Fri */
        rb->snprintf(wt.alarm[i].label, sizeof(wt.alarm[i].label), "Alarm %d", i + 1);
    }
    for (int i = 0; i < N_MEDS; i++) {
        wt.med[i].nt = 1;
        wt.med[i].t[0] = 8 * 60; wt.med[i].t[1] = 14 * 60; wt.med[i].t[2] = 20 * 60;
    }
    wt.cd_m = 5;
}

void wt_save(void)
{
    if (!loaded)
        return;
    wt.magic = TD_MAGIC; wt.version = TD_VERSION; wt.size = sizeof(wt);
    wt.crc = crc_of(&wt);
    rb->mkdir("/.rockbox");
    rb->mkdir(SAVE_DIR);
    int fd = rb->open(TD_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0)
        return;
    rb->write(fd, &wt, sizeof(wt));
    rb->close(fd);
}

static void ensure_loaded(void)
{
    if (loaded)
        return;
    loaded = true;
    defaults();
    int fd = rb->open(TD_PATH, O_RDONLY);
    if (fd < 0)
        return;
    struct { uint32_t magic; uint16_t version, size; } hdr;      /* check before trusting the rest */
    bool ok = rb->read(fd, &hdr, 8) == 8 && hdr.magic == TD_MAGIC && hdr.version == TD_VERSION
              && hdr.size == sizeof(wt);
    if (ok) {
        rb->memcpy(&wt, &hdr, 8);
        ok = rb->read(fd, (uint8_t *)&wt + 8, sizeof(wt) - 8) == (ssize_t)(sizeof(wt) - 8)
             && wt.crc == crc_of(&wt);
    }
    rb->close(fd);
    if (!ok)
        defaults();
    else
        wt_time_load_fix();
}

/* ------------------------------------------------------------------ input */

bool wt_usb(void) { return usb_hit; }

static void save_cb(void *p)
{
    (void)p;
    pet_save();
    wt_save();
}

/* Same key map as the pet game's wg_key, but it also notices USB so every
 * screen can unwind, and it keeps the alarms ticking while a tool is open. */
int wt_key(int timeout)
{
    if (usb_hit)
        return K_BACK;
    long ev = rb->button_get_w_tmo(timeout);
    pet_tick_session();
    woodland_tools_tick();
    if (ev == BUTTON_NONE)
        return K_NONE;
    if (ev & SYS_EVENT) {
        if (ev == SYS_USB_CONNECTED)
            usb_hit = true;
        else if (ev == SYS_BATTERY_UPDATE || ev == SYS_POWEROFF)
            save_cb(NULL);
        rb->default_event_handler_ex(ev, save_cb, NULL);
        return usb_hit ? K_BACK : K_NONE;
    }
    if (ev & BUTTON_REL)
        return K_NONE;
    bool rep = ev & BUTTON_REPEAT;
    switch (ev & ~BUTTON_REPEAT) {
    case BUTTON_UP: return K_UP;
    case BUTTON_DOWN: return K_DOWN;
    case BUTTON_LEFT: return K_LEFT;
    case BUTTON_RIGHT: return K_RIGHT;
    case BUTTON_SELECT: return rep ? K_NONE : K_OK;     /* hold-SELECT is power: never used */
    case BUTTON_VOL_DOWN:
    case BUTTON_POWER: return rep ? K_NONE : K_BACK;
    }
    return K_NONE;
}

/* ------------------------------------------------------------------ drawing helpers */

void wt_frame(const char *title)
{
    gfx_scene(false);
    gfx_panel(2, 2, WG_W - 4, 16, col_orange);
    gfx_text_c(WG_W / 2, 6, title, col_cream);
}

void wt_hint(int y, const char *s)
{
    gfx_text_c(WG_W / 2, y, s, col_brown);
}

/* list with a "< Back" row: Left or Back leaves. Returns the item or -1. */
int wt_list(const char *title, struct li *it, int n, int sel, int rowh, int top, int bottom,
            void (*extra)(void))
{
    int rows = n + 1, first = 0;
    int vis = (bottom - top) / rowh;
    if (vis > rows)
        vis = rows;
    for (;;) {
        wt_frame(title);
        if (extra)
            extra();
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
            gfx_text(8, ty, it[k].text, col_brown);
            if (it[k].right[0])
                gfx_text(WG_W - 8 - gfx_text_w(it[k].right), ty, it[k].right, col_brown);
        }
        gfx_update();
        switch (wt_key(HZ / 5)) {
        case K_UP: sel = (sel + rows - 1) % rows; break;
        case K_DOWN: sel = (sel + 1) % rows; break;
        case K_OK: return sel >= n ? -1 : sel;
        case K_LEFT:
        case K_BACK: return -1;
        }
    }
}

bool wt_confirm(const char *l1, const char *l2)
{
    bool yes = false;
    for (;;) {
        gfx_panel(6, 50, WG_W - 12, 62, col_cream);
        gfx_text_c(WG_W / 2, 56, l1, col_brown);
        gfx_text_c(WG_W / 2, 56 + font_h + 3, l2, col_brown);
        for (int i = 0; i < 2; i++) {
            bool on = (i == 1) == yes;
            gfx_rrect(20 + i * 46, 88, 38, 16, 3, on ? col_orange : col_shadow);
            gfx_text_c(39 + i * 46, 92, i ? "Yes" : "No", on ? col_cream : col_brown);
        }
        gfx_update();
        switch (wt_key(HZ / 5)) {
        case K_LEFT: yes = false; break;
        case K_RIGHT: yes = true; break;
        case K_OK: return yes;
        case K_BACK: return false;
        }
    }
}

/* ---- seven-segment digits for the big clock faces ---- */

static void seg_digit(int x, int y, int dw, int dh, int d, fb_data c)
{
    static const uint8_t m[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    int th = dw / 5 + 1, hh = dh / 2;
    uint8_t s = m[d];
    if (s & 1)  gfx_rect(x + 1, y, dw - 2, th, c);
    if (s & 2)  gfx_rect(x + dw - th, y + 1, th, hh - 1, c);
    if (s & 4)  gfx_rect(x + dw - th, y + hh, th, hh - 1, c);
    if (s & 8)  gfx_rect(x + 1, y + dh - th, dw - 2, th, c);
    if (s & 16) gfx_rect(x, y + hh, th, hh - 1, c);
    if (s & 32) gfx_rect(x, y + 1, th, hh - 1, c);
    if (s & 64) gfx_rect(x + 1, y + hh - th / 2, dw - 2, th, c);
}

static int seg_adv(char ch, int dw)
{
    return ch == ':' ? dw / 2 + 2 : ch == '.' ? dw / 3 + 2 : ch == ' ' ? dw / 2 : dw + 3;
}

/* draw digits, ':' '.' ' ' centred on cx; other characters are skipped */
void wt_seg_text(int cx, int y, int dw, int dh, const char *s, fb_data c)
{
    int w = 0, th = dw / 5 + 1;
    for (const char *p = s; *p; p++)
        w += seg_adv(*p, dw);
    int x = cx - (w - 3) / 2;
    for (const char *p = s; *p; p++) {
        if (*p >= '0' && *p <= '9')
            seg_digit(x, y, dw, dh, *p - '0', c);
        else if (*p == ':') {
            gfx_rect(x + 1, y + dh / 3 - th / 2, th, th, c);
            gfx_rect(x + 1, y + 2 * dh / 3 - th / 2, th, th, c);
        } else if (*p == '.')
            gfx_rect(x + 1, y + dh - th, th, th, c);
        x += seg_adv(*p, dw);
    }
}

/* ------------------------------------------------------------------ chime + alert */

void wt_chime_once(void)
{
    static const uint16_t amp[3] = { 2500, 6000, 12000 };
    static const uint16_t hz[3] = { 988, 1319, 1568 };
    int a = amp[wt.vol > 2 ? 2 : wt.vol];
    for (int i = 0; i < 3; i++) {
        rb->beep_play(hz[i], 110, a);
        rb->sleep(HZ / 7);
    }
}

static void set_dim(bool want)
{
    if (want == dimmed)
        return;
    dimmed = want;
#ifdef HAVE_BACKLIGHT_BRIGHTNESS
    rb->backlight_set_brightness(want ? MIN_BRIGHTNESS_SETTING : rb->global_settings->brightness);
#endif
}

/* Full-screen alert. kind AL_MED has Taken/Snooze buttons; others OK only.
 * Returns true for "Taken" (meds) / dismissed. */
static bool run_alert(int kind, const char *l1, const char *l2)
{
    bool paused = false, pick = false;     /* pick: false = Taken */
    int st = rb->audio_status();
    if ((st & AUDIO_STATUS_PLAY) && !(st & AUDIO_STATUS_PAUSE)) {
        rb->audio_pause();
        paused = true;
    }
    set_dim(false);
    in_alert = true;
    long start = *rb->current_tick, next_chime = start;
    bool taken = true;
    for (;;) {
        long t = *rb->current_tick;
        if (TIME_AFTER(t, next_chime)) {
            wt_chime_once();
            next_chime = *rb->current_tick + 2 * HZ;
        }
        rb->backlight_on();
        rb->reset_poweroff_timer();
        bool flash = ((t - start) / (HZ / 2)) & 1;
        gfx_scene(true);
        gfx_panel(4, 8, WG_W - 8, 144, col_cream);
        gfx_rrect(8, 12, WG_W - 16, 18, 3, flash ? col_orange : col_sel);
        gfx_text_c(WG_W / 2, 17, kind == AL_ALARM ? "Alarm" : kind == AL_MED ? "Reminder" : "Time's up",
                   col_brown);
        struct tm *tm = rb->get_time();
        char b[12];
        if (kind == AL_ALARM || kind == AL_MED) {
            rb->snprintf(b, sizeof(b), "%02d:%02d", tm->tm_hour, tm->tm_min);
            wt_seg_text(WG_W / 2, 38, 16, 28, b, col_navy);
        } else {
            gfx_icon(IC_BOLT, WG_W / 2 - 8, 40);
        }
        gfx_text_c(WG_W / 2, 76, l1, col_brown);
        if (l2 && l2[0])
            gfx_text_c(WG_W / 2, 88, l2, col_brown);
        if (kind == AL_MED) {
            for (int i = 0; i < 2; i++) {
                bool on = (i == 1) == pick;
                gfx_rrect(10, 104 + i * 22, WG_W - 20, 18, 3, on ? col_orange : col_shadow);
                gfx_text_c(WG_W / 2, 109 + i * 22, i ? "Snooze 10 min" : "Taken", on ? col_cream : col_brown);
            }
        } else {
            gfx_rrect(24, 118, WG_W - 48, 20, 3, col_orange);
            gfx_text_c(WG_W / 2, 124, "OK", col_cream);
        }
        gfx_update();
        int k = wt_key(HZ / 10);
        if (usb_hit) {
            taken = false;                 /* USB while ringing: treat as snooze */
            break;
        }
        if (kind == AL_MED && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT))
            pick = !pick;
        if (k == K_OK) {
            taken = !(kind == AL_MED && pick);
            break;
        }
    }
    in_alert = false;
    if (paused)
        rb->audio_resume();
    rb->button_clear_queue();
    return taken;
}

/* ------------------------------------------------------------------ pet-loop entry points */

bool woodland_tools_keep_awake(void)
{
    ensure_loaded();
    return wt_time_armed();
}

void woodland_tools_tick(void)
{
    static long next, next_awake;
    long t = *rb->current_tick;
    if (in_tick || in_alert || TIME_AFTER(next, t))
        return;
    in_tick = true;
    next = t + HZ / 4;
    ensure_loaded();
    bool armed = wt_time_armed();
    if (armed && !TIME_AFTER(next_awake, t)) {
        rb->reset_poweroff_timer();                  /* no idle power-off while armed */
        next_awake = t + 5 * HZ;
    }
    set_dim(armed && wt.dim && !in_menu);
    char l1[24], l2[24];
    int kind, idx, slot;
    if (wt_time_due(l1, l2, &kind, &idx, &slot)) {
        bool taken = run_alert(kind, l1, l2);
        wt_time_done(kind, idx, slot, taken);
        wt_save();
        set_dim(false);
    }
    in_tick = false;
}

/* ------------------------------------------------------------------ settings + menu */

static void settings_screen(void)
{
    int row = 0;
    for (;;) {
        static const char *const vname[3] = { "Soft", "Medium", "Loud" };
        wt_frame("Tools settings");
        gfx_panel(2, 22, WG_W - 4, 4 * 14 + 4, col_cream);
        for (int r = 0; r < 4; r++) {
            int y = 24 + r * 14, ty = y + 3;
            if (r == row)
                gfx_rrect(4, y, WG_W - 8, 13, 2, col_sel);
            if (r == 3) {
                gfx_text(8, ty, "< Back", col_brown);
                continue;
            }
            gfx_text(8, ty, r == 0 ? "Clock" : r == 1 ? "Chime" : "Dim when armed", col_brown);
            const char *v = r == 0 ? (wt.h24 ? "24 hour" : "12 hour") : r == 1 ? vname[wt.vol > 2 ? 2 : wt.vol]
                                                                              : (wt.dim ? "On" : "Off");
            gfx_text(WG_W - 22 - gfx_text_w(v), ty, v, col_brown);
            gfx_text(WG_W - 18 - 0, ty, ">", col_brown);
            gfx_text(WG_W - 22 - gfx_text_w(v) - 8, ty, "<", col_brown);
        }
        gfx_panel(2, 86, WG_W - 4, 44, col_cream);
        gfx_text_c(WG_W / 2, 91, "Alarms and reminders", col_brown);
        gfx_text_c(WG_W / 2, 101, "only ring while the", col_brown);
        gfx_text_c(WG_W / 2, 111, "player is switched on.", col_brown);
        gfx_text_c(WG_W / 2, 121, "Left/Right: change", col_brown);
        gfx_update();
        int k = wt_key(HZ / 5), d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (k == K_UP) row = (row + 3) % 4;
        else if (k == K_DOWN) row = (row + 1) % 4;
        else if (k == K_BACK || (k == K_OK && row == 3)) break;
        else if (d && row < 3) {
            if (row == 0) wt.h24 ^= 1;
            else if (row == 1) { wt.vol = (wt.vol + 3 + d) % 3; wt_chime_once(); }
            else wt.dim ^= 1;
        }
    }
    wt_save();
}

static void menu_extra(void)
{
    gfx_panel(2, 122, WG_W - 4, 36, col_cream);
    if (wt_time_armed()) {
        gfx_text_c(WG_W / 2, 126, "Keep me switched on", col_brown);
        gfx_text_c(WG_W / 2, 136, "for alarms", col_brown);
        gfx_text_c(WG_W / 2, 146, "(screen dims)", col_grey);
    } else {
        gfx_text_c(WG_W / 2, 130, "Nothing armed", col_brown);
        gfx_text_c(WG_W / 2, 142, "Alarms need me on", col_grey);
    }
}

int woodland_tools_menu(void)
{
    static const char *const name[7] = { "Alarm clock", "Reminders", "Stopwatch", "Countdown",
                                         "Calculator", "Notepad", "Settings" };
    struct li it[7];
    int sel = 0;
    ensure_loaded();
    usb_hit = false;
    in_menu = true;
    set_dim(false);
    rb->button_clear_queue();
    while (!usb_hit) {
        for (int i = 0; i < 7; i++) {
            rb->strlcpy(it[i].text, name[i], sizeof(it[i].text));
            it[i].right[0] = 0;
            it[i].icon = -1;
            if (i < 6)
                wt_time_summary(i, it[i].right, sizeof(it[i].right));
        }
        sel = wt_list("Tools", it, 7, sel < 0 ? 0 : sel, 12, 22, 120, menu_extra);
        switch (sel) {
        case 0: wt_alarm_screen(); break;
        case 1: wt_meds_screen(); break;
        case 2: wt_stopwatch_screen(); break;
        case 3: wt_countdown_screen(); break;
        case 4: wt_calc_screen(); break;
        case 5: wt_notes_screen(); break;
        case 6: settings_screen(); break;
        default: goto out;
        }
    }
out:
    wt_save();
    in_menu = false;
    return usb_hit ? 1 : 0;
}
