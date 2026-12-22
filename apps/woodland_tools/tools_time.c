/* Woodland Tools: alarm clock, medication reminders, stopwatch, countdown. */
#include "tools_int.h"

static uint32_t al_fired[N_ALARMS];            /* minute stamp of the last ring */
static uint32_t med_hold[N_MEDS][MED_TIMES];   /* RTC second until which a dose stays quiet */
static long sw_t0;                             /* current_tick when the stopwatch last started */

#define MED_WINDOW 90                          /* minutes a missed dose can still be reminded */
#define SNOOZE_S   600

static const char dayc[7] = { 'M', 'T', 'W', 'T', 'F', 'S', 'S' };   /* Mon..Sun */
static const uint8_t daybit[7] = { 1, 2, 3, 4, 5, 6, 0 };            /* weekday number of each */

/* ------------------------------------------------------------------ shared */

static bool taken_at(int med, uint32_t day, int k)
{
    int s = day % 7;
    return wt.logday[s] == day && (wt.log[s][med] >> k & 1);
}

static void set_taken(int med, uint32_t day, int k)
{
    int s = day % 7;
    if (wt.logday[s] != day) {
        rb->memset(wt.log[s], 0, sizeof(wt.log[s]));
        wt.logday[s] = day;
    }
    wt.log[s][med] |= 1 << k;
}

/* quiet the occurrence of an alarm that is already "now" (so editing it
 * does not make it ring straight away) */
static void alarm_quiet(int i)
{
    uint32_t now = wt_now();
    if (!now)
        return;
    int mn = (now % 86400) / 60, am = wt.alarm[i].h * 60 + wt.alarm[i].m;
    uint32_t day = now / 86400 - (mn < am ? 1 : 0);
    if ((mn - am + 1440) % 1440 < 10)
        al_fired[i] = day * 1440 + am;
}

static void med_quiet(int i)
{
    uint32_t now = wt_now();
    if (!now)
        return;
    int mn = (now % 86400) / 60;
    for (int k = 0; k < MED_TIMES; k++) {
        int d = (mn - wt.med[i].t[k] + 1440) % 1440;
        med_hold[i][k] = d < MED_WINDOW ? now + (MED_WINDOW - d) * 60 : 0;
    }
}

bool wt_time_armed(void)
{
    for (int i = 0; i < N_ALARMS; i++)
        if (wt.alarm[i].on)
            return true;
    for (int i = 0; i < N_MEDS; i++)
        if (wt.med[i].on)
            return true;
    return wt.cd_run;
}

void wt_time_load_fix(void)
{
    uint32_t n = rtc_now();
    if (wt.sw_run) {
        if (n && wt.sw_rtc0 && n >= wt.sw_rtc0)
            sw_t0 = *rb->current_tick - (long)(n - wt.sw_rtc0) * HZ;
        else
            wt.sw_run = 0;
    }
    if (wt.cd_run && (!n || wt.cd_end < 1000000000u)) {     /* was timed on a session clock */
        wt.cd_run = 0;
        wt.cd_rem = 0;
    }
    for (int i = 0; i < N_ALARMS; i++)
        alarm_quiet(i);
    for (int i = 0; i < N_MEDS; i++)
        med_quiet(i);
}

static uint32_t cd_preset(void) { return wt.cd_h * 3600u + wt.cd_m * 60u + wt.cd_s; }

static uint32_t wt_cd_left(void)
{
    if (wt.cd_run) {
        uint32_t n = wt_now_any();
        return wt.cd_end > n ? wt.cd_end - n : 0;
    }
    return wt.cd_rem;
}

/* Is something ringing? Fills the two alert lines. */
bool wt_time_due(char *l1, char *l2, int *kind, int *idx, int *slot)
{
    static long last;
    long t = *rb->current_tick;
    if (TIME_AFTER(last + HZ / 2, t))
        return false;
    last = t;
    if (wt.cd_run && wt_cd_left() == 0) {
        rb->strlcpy(l1, "Countdown", 24);
        l2[0] = 0;
        *kind = AL_CD; *idx = *slot = 0;
        return true;
    }
    uint32_t now = wt_now();
    if (!now)
        return false;
    uint32_t day = now / 86400;
    int mn = (now % 86400) / 60;
    for (int i = 0; i < N_ALARMS; i++) {
        const struct t_alarm *a = &wt.alarm[i];
        if (!a->on)
            continue;
        int am = a->h * 60 + a->m;
        if ((mn - am + 1440) % 1440 >= 10)
            continue;
        uint32_t ad = day - (mn < am ? 1 : 0), stamp = ad * 1440 + am;
        if (stamp == al_fired[i] || (a->days && !(a->days >> ((ad + 4) % 7) & 1)))
            continue;
        al_fired[i] = stamp;
        rb->strlcpy(l1, a->label[0] ? a->label : "Alarm", 24);
        l2[0] = 0;
        *kind = AL_ALARM; *idx = i; *slot = 0;
        return true;
    }
    for (int i = 0; i < N_MEDS; i++) {
        const struct t_med *m = &wt.med[i];
        if (!m->on)
            continue;
        for (int k = 0; k < m->nt; k++) {
            int d = (mn - m->t[k] + 1440) % 1440;
            if (d >= MED_WINDOW || now < med_hold[i][k] || taken_at(i, day - (mn < m->t[k] ? 1 : 0), k))
                continue;
            char tb[8];
            wt_fmt_time(tb, sizeof(tb), m->t[k]);
            rb->strlcpy(l1, m->name[0] ? m->name : "Reminder", 24);
            rb->snprintf(l2, 24, "%s  %s", m->dose, tb);
            med_hold[i][k] = now + 30;          /* in case the alert is interrupted */
            *kind = AL_MED; *idx = i; *slot = k;
            return true;
        }
    }
    return false;
}

void wt_time_done(int kind, int idx, int slot, bool taken)
{
    uint32_t now = wt_now();
    if (kind == AL_CD) {
        wt.cd_run = 0;
        wt.cd_rem = 0;
    } else if (kind == AL_ALARM) {
        if (!wt.alarm[idx].days)
            wt.alarm[idx].on = 0;               /* a one-off alarm switches itself off */
    } else if (now) {
        int mn = (now % 86400) / 60;
        if (taken)
            set_taken(idx, now / 86400 - (mn < wt.med[idx].t[slot] ? 1 : 0), slot);
        else
            med_hold[idx][slot] = now + SNOOZE_S;
    }
}

int wt_time_summary(int tool, char *b, size_t n)
{
    int c = 0;
    b[0] = 0;
    if (tool == 0 || tool == 1) {
        for (int i = 0; i < (tool ? N_MEDS : N_ALARMS); i++)
            c += tool ? wt.med[i].on : wt.alarm[i].on;
        rb->snprintf(b, n, c ? "%d on" : "off", c);
    } else if (tool == 2) {
        rb->strlcpy(b, wt.sw_run ? "running" : wt.sw_acc ? "stopped" : "", n);
    } else if (tool == 3) {
        rb->strlcpy(b, wt.cd_run ? "running" : wt.cd_rem ? "paused" : "", n);
    } else if (tool == 5) {
        rb->snprintf(b, n, "%d/%d", wt_notes_count(), N_NOTES);
    }
    return c;
}

/* ------------------------------------------------------------------ alarm clock */

static void clock_panel(int y)
{
    struct tm *tm = rb->get_time();
    char b[24];
    gfx_panel(2, y, WG_W - 4, 38, col_cream);
    if (wt_now()) {
        if (wt.h24)
            rb->snprintf(b, sizeof(b), "%02d:%02d", tm->tm_hour, tm->tm_min);
        else
            rb->snprintf(b, sizeof(b), "%2d:%02d", tm->tm_hour % 12 ? tm->tm_hour % 12 : 12, tm->tm_min);
        wt_seg_text(WG_W / 2 - (wt.h24 ? 0 : 6), y + 4, 13, 20, b, col_navy);
        if (!wt.h24)
            gfx_text(WG_W - 22, y + 20, tm->tm_hour < 12 ? "am" : "pm", col_navy);
        rb->snprintf(b, sizeof(b), "%s %02d/%02d/%02d", wt_dayname[tm->tm_wday], tm->tm_mday, tm->tm_mon + 1,
                     tm->tm_year % 100);
        gfx_text_c(WG_W / 2, y + 28, b, col_brown);
    } else {
        gfx_text_c(WG_W / 2, y + 12, "The clock is not set", col_brown);
    }
}

static void days_text(const struct t_alarm *a, char *b)
{
    for (int i = 0; i < 7; i++)
        b[i] = (a->days >> daybit[i] & 1) ? dayc[i] : '-';
    b[7] = 0;
}

static void alarm_edit(int i)
{
    struct t_alarm *a = &wt.alarm[i];
    int row = 0, dc = 0;
    for (;;) {
        char b[24];
        wt_frame("Edit alarm");
        gfx_panel(2, 22, WG_W - 4, 6 * 14 + 4, col_cream);
        for (int r = 0; r < 6; r++) {
            int y = 24 + r * 14, ty = y + 3;
            if (r == row)
                gfx_rrect(4, y, WG_W - 8, 13, 2, col_sel);
            static const char *const nm[5] = { "Alarm", "Hour", "Minute", "Days", "Label" };
            if (r == 5) {
                gfx_text(8, ty, "< Back", col_brown);
                continue;
            }
            gfx_text(8, ty, r == 3 && !a->days ? "Once" : nm[r], col_brown);
            if (r == 3) {
                for (int d = 0; d < 7; d++) {
                    int x = 46 + d * 11;
                    if (a->days >> daybit[d] & 1)
                        gfx_rrect(x - 1, y, 10, 13, 2, col_orange);
                    if (r == row && d == dc)
                        gfx_rect(x - 1, y + 12, 10, 1, col_brown);
                    char s[2] = { dayc[d], 0 };
                    gfx_text(x + 1, ty, s, a->days >> daybit[d] & 1 ? col_cream : col_brown);
                }
                continue;
            }
            if (r == 0) rb->strlcpy(b, a->on ? "On" : "Off", sizeof(b));
            else if (r == 1) rb->snprintf(b, sizeof(b), "%02d", a->h);
            else if (r == 2) rb->snprintf(b, sizeof(b), "%02d", a->m);
            else rb->strlcpy(b, a->label, sizeof(b));
            if (r != 4) {
                gfx_text(WG_W - 22 - gfx_text_w(b), ty, b, col_brown);
                gfx_text(WG_W - 18, ty, ">", col_brown);
                gfx_text(WG_W - 22 - gfx_text_w(b) - 8, ty, "<", col_brown);
            } else {
                gfx_text(WG_W - 10 - gfx_text_w(b), ty, b, col_brown);
            }
        }
        gfx_panel(2, 112, WG_W - 4, 44, col_cream);
        rb->snprintf(b, sizeof(b), "%02d:%02d", a->h, a->m);
        wt_seg_text(WG_W / 2, 117, 13, 22, b, a->on ? col_navy : col_grey);
        days_text(a, b);
        gfx_text_c(WG_W / 2, 143, b, col_brown);
        gfx_update();
        int k = wt_key(HZ / 5), d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (k == K_UP) row = (row + 5) % 6;
        else if (k == K_DOWN) row = (row + 1) % 6;
        else if (k == K_BACK || (k == K_OK && row == 5)) break;
        else if (k == K_OK && row == 4) {
            char t[9];
            rb->strlcpy(t, a->label, sizeof(t));
            if (wt_keyboard("Alarm label", t, 8))
                rb->strlcpy(a->label, t, sizeof(a->label));
        } else if (k == K_OK && row == 3) a->days ^= 1 << daybit[dc];
        else if (k == K_OK && row == 0) a->on ^= 1;
        else if (d) {
            if (row == 0) a->on ^= 1;
            else if (row == 1) a->h = (a->h + 24 + d) % 24;
            else if (row == 2) a->m = (a->m + 60 + d) % 60;
            else if (row == 3) dc = (dc + 7 + d) % 7;
        }
    }
    alarm_quiet(i);
    wt_save();
}

static void alarm_extra(void)
{
    clock_panel(20);
    gfx_panel(2, 132, WG_W - 4, 26, col_cream);
    if (wt_time_armed()) {
        wt_hint(135, "Keep me switched on");
        wt_hint(145, "for alarms");
    } else {
        wt_hint(135, "Alarms only ring");
        wt_hint(145, "while I am on");
    }
}

void wt_alarm_screen(void)
{
    int sel = 0;
    struct li it[N_ALARMS];
    while (!wt_usb()) {
        for (int i = 0; i < N_ALARMS; i++) {
            char t[8], d[8];
            wt_fmt_time(t, sizeof(t), wt.alarm[i].h * 60 + wt.alarm[i].m);
            days_text(&wt.alarm[i], d);
            rb->snprintf(it[i].text, sizeof(it[i].text), "%s %s", t, wt.alarm[i].label);
            rb->snprintf(it[i].right, sizeof(it[i].right), "%s", wt.alarm[i].on ? "ON" : "off");
            it[i].icon = -1;
        }
        sel = wt_list("Alarm clock", it, N_ALARMS, sel < 0 ? 0 : sel, 14, 61, 130, alarm_extra);
        if (sel < 0)
            break;
        alarm_edit(sel);
    }
}

/* ------------------------------------------------------------------ medication reminders */

static void med_edit(int i)
{
    struct t_med *m = &wt.med[i];
    int row = 0;
    for (;;) {
        /* rows: name, dose, per day, time x nt, on, back */
        int nr = 5 + m->nt;
        char b[24];
        wt_frame("Reminder");
        gfx_panel(2, 22, WG_W - 4, nr * 14 + 4, col_cream);
        for (int r = 0; r < nr; r++) {
            int y = 24 + r * 14, ty = y + 3;
            if (r == row)
                gfx_rrect(4, y, WG_W - 8, 13, 2, col_sel);
            if (r == nr - 1) {
                gfx_text(8, ty, "< Back", col_brown);
                continue;
            }
            bool arrows = false;
            const char *lab;
            if (r == 0) { lab = "Name"; rb->strlcpy(b, m->name[0] ? m->name : "-", sizeof(b)); }
            else if (r == 1) { lab = "Dose"; rb->strlcpy(b, m->dose[0] ? m->dose : "-", sizeof(b)); }
            else if (r == 2) { lab = "Per day"; rb->snprintf(b, sizeof(b), "%d", m->nt); arrows = true; }
            else if (r < 3 + m->nt) {
                static const char *const tl[3] = { "Time 1", "Time 2", "Time 3" };
                lab = tl[r - 3];
                wt_fmt_time(b, sizeof(b), m->t[r - 3]);
                arrows = true;
            } else { lab = "Reminder"; rb->strlcpy(b, m->on ? "On" : "Off", sizeof(b)); arrows = true; }
            gfx_text(8, ty, lab, col_brown);
            if (arrows) {
                gfx_text(WG_W - 22 - gfx_text_w(b), ty, b, col_brown);
                gfx_text(WG_W - 18, ty, ">", col_brown);
                gfx_text(WG_W - 22 - gfx_text_w(b) - 8, ty, "<", col_brown);
            } else {
                gfx_text(WG_W - 10 - gfx_text_w(b), ty, b, col_brown);
            }
        }
        gfx_update();
        int k = wt_key(HZ / 5), d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
        if (row >= nr)
            row = nr - 1;
        if (k == K_UP) row = (row + nr - 1) % nr;
        else if (k == K_DOWN) row = (row + 1) % nr;
        else if (k == K_BACK || (k == K_OK && row == nr - 1)) break;
        else if (k == K_OK && row < 2) {
            char t[12];
            char *dst = row ? m->dose : m->name;
            rb->strlcpy(t, dst, sizeof(t));
            if (wt_keyboard(row ? "Dose" : "Name", t, row ? 8 : 10))
                rb->strlcpy(dst, t, row ? sizeof(m->dose) : sizeof(m->name));
        } else if (k == K_OK && row == nr - 2) m->on ^= 1;
        else if (d) {
            if (row == 2) { m->nt = (m->nt + 2 + d) % 3 + 1; if (row >= 5 + m->nt) row = 4 + m->nt; }
            else if (row >= 3 && row < 3 + m->nt) m->t[row - 3] = (m->t[row - 3] + 1440 + 5 * d) % 1440;
            else if (row == nr - 2) m->on ^= 1;
        }
    }
    med_quiet(i);
    wt_save();
}

/* 7-day log: one row per reminder, one square per day, oldest to today */
static void med_log(void)
{
    for (;;) {
        uint32_t now = wt_now_any(), today = now / 86400;
        wt_frame("Dose log");
        gfx_panel(2, 22, WG_W - 4, 112, col_cream);
        for (int d = 0; d < 7; d++) {
            char s[2] = { dayc[(today - 6 + d + 3) % 7], 0 };      /* day 0 (1970-01-01) was a Thursday */
            gfx_text(47 + d * 11, 26, s, d == 6 ? col_orange : col_brown);
        }
        int rows = 0;
        for (int i = 0; i < N_MEDS; i++) {
            const struct t_med *m = &wt.med[i];
            if (!m->name[0] && !m->on)
                continue;
            int y = 38 + rows++ * 15;
            char nm[8];
            rb->strlcpy(nm, m->name[0] ? m->name : "Reminder", sizeof(nm));
            gfx_text(7, y + 2, nm, col_brown);
            for (int d = 0; d < 7; d++) {
                uint32_t day = today - 6 + d;
                int got = 0, s = day % 7;
                if (wt.logday[s] == day)
                    for (int k = 0; k < m->nt; k++)
                        got += wt.log[s][i] >> k & 1;
                int x = 46 + d * 11;
                gfx_rrect(x, y, 10, 12, 2, col_brown);
                gfx_rrect(x + 1, y + 1, 8, 10, 1, col_cream);
                if (got >= m->nt)
                    gfx_rrect(x + 1, y + 1, 8, 10, 1, col_green);
                else if (got)
                    gfx_rect(x + 1, y + 6, 8, 5, col_orange);
            }
        }
        if (!rows)
            gfx_text_c(WG_W / 2, 60, "No reminders yet", col_brown);
        gfx_text_c(WG_W / 2, 112, "green: all taken", col_brown);
        gfx_text_c(WG_W / 2, 122, "orange: some taken", col_brown);
        gfx_panel(2, 138, WG_W - 4, 16, col_sel);
        gfx_text_c(WG_W / 2, 142, "< Back", col_brown);
        gfx_update();
        int k = wt_key(HZ / 2);
        if (k == K_OK || k == K_LEFT || k == K_BACK)
            return;
    }
}

static void med_extra(void)
{
    gfx_panel(2, 122, WG_W - 4, 36, col_cream);
    gfx_text_c(WG_W / 2, 126, "Reminders only. They", col_brown);
    gfx_text_c(WG_W / 2, 136, "ring while I am on:", col_brown);
    gfx_text_c(WG_W / 2, 146, "keep me switched on", col_brown);
}

void wt_meds_screen(void)
{
    int sel = 0;
    struct li it[N_MEDS + 1];
    while (!wt_usb()) {
        for (int i = 0; i < N_MEDS; i++) {
            const struct t_med *m = &wt.med[i];
            rb->strlcpy(it[i].text, m->name[0] ? m->name : "(empty)", sizeof(it[i].text));
            if (m->on)
                wt_fmt_time(it[i].right, sizeof(it[i].right), m->t[0]);
            else
                rb->strlcpy(it[i].right, "off", sizeof(it[i].right));
            it[i].icon = -1;
        }
        rb->strlcpy(it[N_MEDS].text, "Dose log (7 days)", sizeof(it[0].text));
        it[N_MEDS].right[0] = 0;
        sel = wt_list("Reminders", it, N_MEDS + 1, sel < 0 ? 0 : sel, 12, 22, 120, med_extra);
        if (sel < 0)
            break;
        if (sel == N_MEDS)
            med_log();
        else
            med_edit(sel);
    }
}

/* ------------------------------------------------------------------ stopwatch */

static uint32_t wt_sw_ticks(void)
{
    return wt.sw_acc + (wt.sw_run ? (uint32_t)(*rb->current_tick - sw_t0) : 0);
}

static void sw_text(char *b, size_t n, uint32_t ticks, bool centis)
{
    uint32_t cs = ticks / (HZ / 100), s = cs / 100;
    if (s >= 3600)
        rb->snprintf(b, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    else if (centis)
        rb->snprintf(b, n, "%02u:%02u.%02u", (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)(cs % 100));
    else
        rb->snprintf(b, n, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

void wt_stopwatch_screen(void)
{
    for (;;) {
        char b[24];
        uint32_t t = wt_sw_ticks();
        wt_frame("Stopwatch");
        gfx_panel(2, 22, WG_W - 4, 36, col_cream);
        sw_text(b, sizeof(b), t, true);
        wt_seg_text(WG_W / 2, 28, t >= 3600 * HZ ? 11 : 12, 24, b, wt.sw_run ? col_navy : col_brown);
        gfx_panel(2, 62, WG_W - 4, 58, col_cream);
        for (int i = 0; i < wt.sw_nlap; i++) {
            char l[12], d[12];
            sw_text(l, sizeof(l), wt.sw_lap[i], true);
            sw_text(d, sizeof(d), wt.sw_lap[i] - (i ? wt.sw_lap[i - 1] : 0), true);
            rb->snprintf(b, sizeof(b), "%d", i + 1);
            gfx_text(8, 66 + i * 10, b, col_orange);
            gfx_text(20, 66 + i * 10, d, col_brown);
            gfx_text(WG_W - 8 - gfx_text_w(l), 66 + i * 10, l, col_grey);
        }
        if (!wt.sw_nlap) {
            wt_hint(80, "Laps appear here");
            wt_hint(92, "(last 5 are kept)");
        }
        gfx_panel(2, 124, WG_W - 4, 34, col_cream);
        gfx_text(8, 128, "OK", col_orange);
        gfx_text(26, 128, wt.sw_run ? "stop" : "start", col_brown);
        gfx_text(8, 138, "Right", col_orange);
        gfx_text(44, 138, "lap", col_brown);
        gfx_text(8, 148, "Down", col_orange);
        gfx_text(38, 148, "reset", col_brown);
        gfx_text(WG_W - 8 - gfx_text_w("Left back"), 148, "Left back", col_grey);
        if (wt.sw_run)
            gfx_text(WG_W - 8 - gfx_text_w("runs on"), 128, "runs on", col_grey);
        gfx_update();
        int k = wt_key(HZ / 20);
        if (k == K_LEFT || k == K_BACK)
            break;
        if (k == K_OK) {
            if (wt.sw_run) {
                wt.sw_acc = wt_sw_ticks();
                wt.sw_run = 0;
            } else {
                sw_t0 = *rb->current_tick;
                wt.sw_rtc0 = wt_now();
                wt.sw_run = 1;
            }
            wt_save();
        } else if (k == K_RIGHT && (wt.sw_run || wt.sw_acc)) {
            if (wt.sw_nlap == N_LAPS) {
                for (int i = 1; i < N_LAPS; i++)
                    wt.sw_lap[i - 1] = wt.sw_lap[i];
                wt.sw_nlap--;
            }
            wt.sw_lap[wt.sw_nlap++] = wt_sw_ticks();
            wt_save();
        } else if (k == K_DOWN && !wt.sw_run) {
            wt.sw_acc = 0;
            wt.sw_nlap = 0;
            wt_save();
        }
    }
    wt_save();
}

/* ------------------------------------------------------------------ countdown */

void wt_countdown_screen(void)
{
    int f = 1;                                  /* field: 0 h, 1 m, 2 s */
    for (;;) {
        char b[8];
        uint32_t left = wt_cd_left();
        bool idle = !wt.cd_run && !wt.cd_rem;
        uint32_t show = idle ? cd_preset() : left;
        int v[3] = { (int)(show / 3600), (int)(show / 60 % 60), (int)(show % 60) };
        if (v[0] > 99) v[0] = 99;
        wt_frame("Countdown");
        gfx_panel(2, 22, WG_W - 4, 54, col_cream);
        for (int i = 0; i < 3; i++) {
            int cx = 19 + i * 32 + 12;
            rb->snprintf(b, sizeof(b), "%02d", v[i]);
            wt_seg_text(cx, 34, 11, 22, b, wt.cd_run ? col_navy : idle ? col_brown : col_grey);
            if (i < 2)
                wt_seg_text(cx + 16, 34, 11, 22, ":", col_brown);
            if (idle && i == f)
                gfx_rect(cx - 12, 60, 25, 3, col_orange);
        }
        gfx_text_c(WG_W / 2, 65, idle ? "hours   min   sec" : wt.cd_run ? "running" : "paused", col_grey);
        gfx_panel(2, 80, WG_W - 4, 54, col_cream);
        if (idle) {
            gfx_text(8, 84, "Up/Down", col_orange); gfx_text(60, 84, "change", col_brown);
            gfx_text(8, 94, "Left/Right", col_orange); gfx_text(76, 94, "field", col_brown);
            gfx_text(8, 104, "OK", col_orange); gfx_text(26, 104, "start", col_brown);
            gfx_text(8, 114, "Left (first)", col_orange); gfx_text(82, 114, "back", col_brown);
        } else {
            gfx_text(8, 84, "OK", col_orange); gfx_text(26, 84, wt.cd_run ? "pause" : "resume", col_brown);
            gfx_text(8, 94, "Down", col_orange); gfx_text(38, 94, "reset", col_brown);
            gfx_text(8, 104, "Left", col_orange); gfx_text(38, 104, "back (keeps going)", col_brown);
        }
        if (wt_time_armed()) {
            wt_hint(138, "Keep me switched on");
            wt_hint(148, "for alarms");
        }
        gfx_update();
        int k = wt_key(HZ / 5);
        if (k == K_BACK)
            break;
        if (idle) {
            uint8_t *p = f == 0 ? &wt.cd_h : f == 1 ? &wt.cd_m : &wt.cd_s;
            int mx = f == 0 ? 24 : 60;
            if (k == K_UP) *p = (*p + 1) % mx;
            else if (k == K_DOWN) *p = (*p + mx - 1) % mx;
            else if (k == K_RIGHT) f = (f + 1) % 3;
            else if (k == K_LEFT) { if (f == 0) break; f--; }
            else if (k == K_OK && cd_preset()) {
                wt.cd_end = wt_now_any() + cd_preset();
                wt.cd_run = 1;
                wt_save();
            }
        } else {
            if (k == K_LEFT)
                break;
            if (k == K_OK) {
                if (wt.cd_run) {
                    wt.cd_rem = wt_cd_left();
                    wt.cd_run = 0;
                    if (!wt.cd_rem)
                        wt.cd_rem = 1;
                } else {
                    wt.cd_end = wt_now_any() + wt.cd_rem;
                    wt.cd_run = 1;
                }
                wt_save();
            } else if (k == K_DOWN) {
                wt.cd_run = 0;
                wt.cd_rem = 0;
                wt_save();
            }
        }
    }
    wt_save();
}
