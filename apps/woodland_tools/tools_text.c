/* Woodland Tools: on-screen keyboard, calculator, notepad. */
#include "tools_int.h"

/* ------------------------------------------------------------------ text layout */

static uint8_t cw[96];                          /* width of each printable char */

static int chw(char c)
{
    if (!cw[0]) {
        for (int i = 0; i < 96; i++) {
            char s[2] = { (char)(32 + i), 0 };
            cw[i] = gfx_text_w(s);
        }
    }
    return ((unsigned char)c >= 32 && (unsigned char)c < 128) ? cw[(unsigned char)c - 32] : cw[0];
}

/* the line starting at s: visible length in *vis, chars consumed returned */
static int line_len(const char *s, int maxw, int *vis)
{
    int w = 0, i = 0, sp = -1;
    for (; s[i] && s[i] != '\n'; i++) {
        w += chw(s[i]);
        if (w > maxw && i > 0) {
            if (sp >= 0) {
                *vis = sp;
                return sp + 1;
            }
            *vis = i;
            return i;
        }
        if (s[i] == ' ')
            sp = i;
    }
    *vis = i;
    return s[i] == '\n' ? i + 1 : i;
}

static int count_lines(const char *s, int maxw)
{
    int n = 0, v;
    while (*s) {
        s += line_len(s, maxw, &v);
        n++;
    }
    return n + ((n && s[-1] == '\n') ? 1 : 0) + (n ? 0 : 1);
}

/* draw lines first..first+rows-1 of s in a box; returns end x/y of the text via cx/cy */
static void draw_text(const char *s, int x, int y, int maxw, int first, int rows, int lh, int *cx, int *cy)
{
    int ln = 0, v;
    char tmp[40];
    if (cx) { *cx = x; *cy = y; }
    while (*s) {
        int used = line_len(s, maxw, &v);
        if (ln >= first && ln < first + rows) {
            int n = v < (int)sizeof(tmp) - 1 ? v : (int)sizeof(tmp) - 1;
            rb->memcpy(tmp, s, n);
            tmp[n] = 0;
            gfx_text(x, y + (ln - first) * lh, tmp, col_brown);
            if (cx) { *cx = x + gfx_text_w(tmp); *cy = y + (ln - first) * lh; }
        }
        s += used;
        ln++;
        if (!*s && s[-1] == '\n' && cx && ln >= first && ln < first + rows) {
            *cx = x;
            *cy = y + (ln - first) * lh;
        }
    }
}

/* ------------------------------------------------------------------ keyboard */

static void kcell(int x, int y, int w, int h, const char *s, bool on)
{
    gfx_rrect(x, y, w, h, 2, on ? col_orange : col_shadow);
    gfx_text_c(x + w / 2, y + (h - font_h) / 2, s, on ? col_cream : col_brown);
}

/* Edits buf (at most maxlen chars) in place. Returns true for Done, false for Back. */
bool wt_keyboard(const char *title, char *buf, int maxlen)
{
    static const char *const page[3] = { "abcdefghijklmnopqrstuvwxyz.,", "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,",
                                         "1234567890.,?!-+=()@:/%&*_'\"" };
    static const uint8_t ncell[6] = { 7, 7, 7, 7, 4, 3 };
    char w[NOTE_LEN + 1], orig[NOTE_LEN + 1];
    int len, pg = 0, r = 0, c = 0;
    rb->strlcpy(w, buf, sizeof(w));
    rb->strlcpy(orig, buf, sizeof(orig));
    len = rb->strlen(w);
    for (;;) {
        char b[16];
        wt_frame(title);
        rb->snprintf(b, sizeof(b), "%d/%d", len, maxlen);
        gfx_text(WG_W - 8 - gfx_text_w(b), 6, b, col_cream);
        gfx_panel(2, 20, WG_W - 4, 46, col_cream);
        int total = count_lines(w, 112), first = total > 4 ? total - 4 : 0, cx, cy;
        draw_text(w, 8, 23, 112, first, 4, 10, &cx, &cy);
        if ((*rb->current_tick / (HZ / 2)) & 1)
            gfx_rect(cx + 1, cy, 5, 8, col_orange);
        gfx_panel(2, 69, WG_W - 4, 55, col_cream);
        for (int rr = 0; rr < 4; rr++)
            for (int cc = 0; cc < 7; cc++) {
                char s[2] = { page[pg][rr * 7 + cc], 0 };
                kcell(4 + cc * 17, 71 + rr * 13, 16, 12, s, rr == r && cc == c);
            }
        gfx_panel(2, 127, WG_W - 4, 31, col_cream);
        static const char *const f4[4] = { "Shift", "123", "Space", "Ret" };
        static const char *const f3[3] = { "Del", "Done", "Back" };
        for (int i = 0; i < 4; i++)
            kcell(4 + i * 30, 129, 29, 13, i == 0 ? (pg == 1 ? "shift" : "Shift") : i == 1 ? (pg == 2 ? "abc" : "123")
                  : i == 3 && maxlen <= 20 ? "" : f4[i], r == 4 && c == i);
        for (int i = 0; i < 3; i++)
            kcell(4 + i * 40, 143, 39, 13, f3[i], r == 5 && c == i);
        gfx_update();
        int k = wt_key(HZ / 5);
        if (k == K_UP) { r = (r + 5) % 6; c = c * ncell[r] / ncell[(r + 1) % 6]; }
        else if (k == K_DOWN) { int o = r; r = (r + 1) % 6; c = c * ncell[r] / ncell[o]; }
        else if (k == K_LEFT) c = (c + ncell[r] - 1) % ncell[r];
        else if (k == K_RIGHT) c = (c + 1) % ncell[r];
        else if (k == K_BACK) { rb->strlcpy(buf, orig, maxlen + 1); return false; }
        else if (k == K_OK) {
            int add = 0;
            if (r < 4 && r * 7 + c < 28 && r < 4) {
                add = page[pg][r * 7 + c];
                if (pg == 1) pg = 0;
            } else if (r == 4) {
                if (c == 0) pg = pg == 1 ? 0 : 1;
                else if (c == 1) pg = pg == 2 ? 0 : 2;
                else if (c == 2) add = ' ';
                else if (maxlen > 20) add = '\n';
            } else if (c == 0) {
                if (len) w[--len] = 0;
            } else if (c == 1) {
                rb->strlcpy(buf, w, maxlen + 1);
                return true;
            } else {
                if (rb->strcmp(w, orig) && !wt_confirm("Discard changes?", ""))
                    continue;
                return false;
            }
            if (add && len < maxlen) {
                w[len++] = add;
                w[len] = 0;
            }
        }
        if (wt_usb()) {                       /* USB: keep what was typed */
            rb->strlcpy(buf, w, maxlen + 1);
            return true;
        }
    }
}

/* ------------------------------------------------------------------ calculator */

#define CS   10000LL                          /* four decimal places */
#define CLIM (1000000000LL * CS)              /* |value| < 1e9 */

static int64_t cparse(const char *e)
{
    int neg = 0, fd = 0;
    int64_t ip = 0, fp = 0;
    if (*e == '-') { neg = 1; e++; }
    for (; *e && *e != '.'; e++)
        ip = ip * 10 + (*e - '0');
    if (*e == '.')
        for (e++; *e && fd < 4; e++, fd++)
            fp = fp * 10 + (*e - '0');
    for (; fd < 4; fd++)
        fp *= 10;
    int64_t v = ip * CS + fp;
    return neg ? -v : v;
}

static void cfmt(int64_t v, char *b, size_t n)
{
    int64_t u = v < 0 ? -v : v;
    char t[24];
    int ip = (int)(u / CS), fp = (int)(u % CS);
    if (fp) {
        rb->snprintf(t, sizeof(t), "%s%d.%04d", v < 0 ? "-" : "", ip, fp);
        for (int l = rb->strlen(t); t[l - 1] == '0'; l--)
            t[l - 1] = 0;
    } else {
        rb->snprintf(t, sizeof(t), "%s%d", v < 0 ? "-" : "", ip);
    }
    rb->strlcpy(b, t, n);
}

/* a op b; false = error (divide by zero or too big) */
static bool ccalc(int64_t a, char op, int64_t b, int64_t *out)
{
    int64_t r;
    int neg = (a < 0) != (b < 0);
    int64_t ua = a < 0 ? -a : a, ub = b < 0 ? -b : b;
    switch (op) {
    case '+': r = a + b; break;
    case '-': r = a - b; break;
    case 'x': {
        int64_t hi = ub / CS, lo = ub % CS;
        if (hi && ua > 9000000000000000000LL / hi)
            return false;
        r = ua * hi + ua * lo / CS;
        if (neg) r = -r;
        break;
    }
    case '/':
        if (!ub)
            return false;
        r = (ua * CS + ub / 2) / ub;
        if (neg) r = -r;
        break;
    default: r = b; break;
    }
    if (r >= CLIM || r <= -CLIM)
        return false;
    *out = r;
    return true;
}

static void draw_div(int cx, int cy, fb_data c)
{
    gfx_rect(cx - 4, cy, 9, 1, c);
    gfx_rect(cx, cy - 4, 2, 2, c);
    gfx_rect(cx, cy + 3, 2, 2, c);
}

void wt_calc_screen(void)
{
    static const char *const lab[20] = { "7", "8", "9", "/", "4", "5", "6", "x", "1", "2", "3", "-",
                                         "0", ".", "=", "+", "C", "+/-", "<", "Back" };
    char ent[16] = "0", sh[16];
    int64_t acc = 0;
    char op = 0;
    bool fresh = true, err = false;
    int sel = 0;
    for (;;) {
        wt_frame("Calculator");
        gfx_panel(2, 20, WG_W - 4, 28, col_cream);
        if (op) {
            cfmt(acc, sh, sizeof(sh));
            char t[24];
            rb->snprintf(t, sizeof(t), "%s %c", sh, op == '/' ? ':' : op);
            gfx_text(WG_W - 8 - gfx_text_w(t), 23, t, col_grey);
        }
        const char *shown = err ? "Error" : ent;
        gfx_text(WG_W - 8 - gfx_text_w(shown), 35, shown, err ? col_orange : col_navy);
        for (int i = 0; i < 20; i++) {
            int x = 4 + (i % 4) * 30, y = 51 + (i / 4) * 21;
            bool on = i == sel;
            gfx_rrect(x, y, 29, 19, 3, on ? col_orange : (i % 4 == 3 || i == 14) ? col_sel : col_cream);
            if (!on)
                gfx_rect(x + 2, y + 18, 25, 1, col_shadow);
            if (i == 3)
                draw_div(x + 14, y + 9, on ? col_cream : col_brown);
            else
                gfx_text_c(x + 14, y + 6, lab[i], on ? col_cream : col_brown);
        }
        gfx_update();
        int k = wt_key(HZ / 5);
        if (k == K_UP) sel = (sel + 16) % 20;
        else if (k == K_DOWN) sel = (sel + 4) % 20;
        else if (k == K_LEFT) sel = sel / 4 * 4 + (sel + 3) % 4;
        else if (k == K_RIGHT) sel = sel / 4 * 4 + (sel + 1) % 4;
        else if (k == K_BACK) break;
        else if (k == K_OK) {
            const char *l = lab[sel];
            int len = rb->strlen(ent);
            if (sel == 19)
                break;
            if (sel == 16) {
                rb->strlcpy(ent, "0", sizeof(ent));
                acc = 0; op = 0; fresh = true; err = false;
            } else if (err) {
                continue;
            } else if ((l[0] >= '0' && l[0] <= '9')) {
                int digits = 0;
                for (int i = 0; ent[i]; i++)
                    digits += ent[i] >= '0' && ent[i] <= '9';
                if (fresh) {
                    ent[0] = l[0]; ent[1] = 0; fresh = false;
                } else if (digits < 8) {
                    if (!rb->strcmp(ent, "0")) { ent[0] = l[0]; }
                    else if (!rb->strcmp(ent, "-0")) { ent[1] = l[0]; }
                    else { ent[len] = l[0]; ent[len + 1] = 0; }
                }
            } else if (sel == 13) {
                if (fresh) { rb->strlcpy(ent, "0.", sizeof(ent)); fresh = false; }
                else if (!rb->strchr(ent, '.') && len < 14) { ent[len] = '.'; ent[len + 1] = 0; }
            } else if (sel == 17) {
                if (ent[0] == '-') rb->memmove(ent, ent + 1, len);
                else if (rb->strcmp(ent, "0") && len < 14) { rb->memmove(ent + 1, ent, len + 1); ent[0] = '-'; }
            } else if (sel == 18) {
                if (!fresh && len > 1 && !(len == 2 && ent[0] == '-')) ent[len - 1] = 0;
                else { rb->strlcpy(ent, "0", sizeof(ent)); fresh = true; }
            } else {                              /* + - x / = */
                char o = sel == 3 ? '/' : sel == 7 ? 'x' : sel == 11 ? '-' : sel == 15 ? '+' : '=';
                if (op && !fresh) {
                    int64_t r;
                    if (ccalc(acc, op, cparse(ent), &r)) {
                        acc = r;
                        cfmt(acc, ent, sizeof(ent));
                    } else {
                        err = true;
                        op = 0;
                        continue;
                    }
                } else if (!op) {
                    acc = cparse(ent);
                }
                op = o == '=' ? 0 : o;
                fresh = true;
            }
        }
    }
}

/* ------------------------------------------------------------------ notepad */

int wt_notes_count(void)
{
    int n = 0;
    for (int i = 0; i < N_NOTES; i++)
        n += wt.note[i][0] != 0;
    return n;
}

static void note_title(int i, char *b, size_t n)
{
    int v, k = 0;
    char t[20];
    if (!wt.note[i][0]) {
        rb->snprintf(b, n, "%d (empty)", i + 1);
        return;
    }
    line_len(wt.note[i], 1000, &v);
    for (; k < v && k < 15; k++)
        t[k] = wt.note[i][k];
    t[k] = 0;
    rb->snprintf(b, n, "%d %s", i + 1, t);
}

/* read a note; OK edits, Right deletes, Left leaves */
static void note_view(int i)
{
    int top = 0;
    for (;;) {
        char b[24];
        int total = count_lines(wt.note[i], 112);
        wt_frame("Note");
        rb->snprintf(b, sizeof(b), "%d", i + 1);
        gfx_text(WG_W - 8 - gfx_text_w(b), 6, b, col_cream);
        gfx_panel(2, 20, WG_W - 4, 110, col_cream);
        draw_text(wt.note[i], 8, 24, 112, top, 10, 10, NULL, NULL);
        if (top > 0) gfx_text(WG_W - 12, 22, "^", col_grey);
        if (top + 10 < total) gfx_text(WG_W - 12, 120, "v", col_grey);
        gfx_panel(2, 134, WG_W - 4, 24, col_cream);
        gfx_text(8, 137, "OK", col_orange);
        gfx_text(26, 137, "edit", col_brown);
        gfx_text(60, 137, "Right", col_orange);
        gfx_text(96, 137, "del", col_brown);
        gfx_text(8, 147, "Up/Down", col_orange);
        gfx_text(62, 147, "scroll", col_brown);
        gfx_update();
        int k = wt_key(HZ / 5);
        if (k == K_UP && top > 0) top--;
        else if (k == K_DOWN && top + 10 < total) top++;
        else if (k == K_LEFT || k == K_BACK) return;
        else if (k == K_OK) {
            if (wt_keyboard("Edit note", wt.note[i], NOTE_LEN))
                wt_save();
            top = 0;
        } else if (k == K_RIGHT) {
            note_title(i, b, sizeof(b));
            if (wt_confirm("Delete this note?", b)) {
                wt.note[i][0] = 0;
                wt_save();
                return;
            }
        }
    }
}

void wt_notes_screen(void)
{
    int sel = 0;
    struct li it[N_NOTES];
    while (!wt_usb()) {
        for (int i = 0; i < N_NOTES; i++) {
            note_title(i, it[i].text, sizeof(it[i].text));
            it[i].right[0] = 0;
            it[i].icon = -1;
        }
        sel = wt_list("Notepad", it, N_NOTES, sel < 0 ? 0 : sel, 14, 22, 156, NULL);
        if (sel < 0)
            break;
        if (!wt.note[sel][0]) {
            if (wt_keyboard("New note", wt.note[sel], NOTE_LEN))
                wt_save();
        } else {
            note_view(sel);
        }
    }
    wt_save();
}
