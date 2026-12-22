/* Fox's Woodland Friends: "Pixel Studio".
 * Draw your own 32x32 chibi character, shown at 3x with a cursor. Designs are
 * saved to /.rockbox/woodland/designs/dN.raw (32x32 RGB565 little-endian,
 * 0xF81F = transparent) so the pet game can use one as her look.
 * Original code, art and templates; GPL-2.0-or-later like the rest of the tree.
 *
 * Five keys only. D-pad moves the cursor (held = fast); SELECT opens the tool
 * menu. In Paint or Erase mode every cursor step draws; "Move" lifts the pen.
 * Holding SELECT is power on this device, so it is never used. */
#include "plugin.h"
#include "templates.h"

#define WOOD_DIR    "/.rockbox/woodland"
#define DESIGN_DIR  WOOD_DIR "/designs"
#define RESULT_PATH WOOD_DIR "/result.txt"

#define W 128
#define H 160
#define N 32
#define CLR 16                  /* palette index 16 = transparent */
#define SLOTS 8
#define CX0 16                  /* canvas origin on screen, 3x scale */
#define CY0 14
#define ZOOM 3

static const uint32_t pal_rgb[16] = {
    0x5c2c1e, 0xee8a3c, 0xfff4e4, 0x3c9650, 0x2c3268, 0xf4a9b8, 0xffffff, 0x9a8a80,
    0xf0a060, 0xe2c29a, 0x8a5236, 0xbfdcf0, 0xe0605a, 0xf0cc60, 0x7cc56a, 0x8a5ac8 };

enum { M_MOVE, M_PAINT, M_ERASE };

static fb_data *fbp;
static int stride, font_h = 8;
static fb_data pal[16], c_orange, c_cream, c_brown, c_green, c_navy, c_shadow, c_sel, c_pink, c_chk1, c_chk2, c_white;
static uint8_t cv[N * N], undo_b[N * N];
static uint8_t slotcv[SLOTS][N * N];
static bool slot_ok[SLOTS], have_undo, dirty, saved_any, mirror, want_exit, usb_hit;
static int cx = 16, cy = 16, cur = 1, mode = M_MOVE, menu_sel;
static long last_move;

/* ----------------------------------------------------------------- drawing */

static fb_data rgb(uint32_t c) { return LCD_RGBPACK((c >> 16) & 255, (c >> 8) & 255, c & 255); }

static void rect(int x, int y, int w, int h, fb_data c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    for (int j = 0; j < h; j++) {
        fb_data *p = fbp + (y + j) * stride + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

static void rrect(int x, int y, int w, int h, int r, fb_data c)
{
    static const signed char cut[4][3] = { {0}, {1}, {2, 1}, {3, 1, 1} };
    rect(x, y + r, w, h - 2 * r, c);
    for (int i = 0; i < r; i++) {
        rect(x + cut[r][i], y + i, w - 2 * cut[r][i], 1, c);
        rect(x + cut[r][i], y + h - 1 - i, w - 2 * cut[r][i], 1, c);
    }
}

static void frame(int x, int y, int w, int h, fb_data c)
{
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c);
    rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c);
}

static void panel(int x, int y, int w, int h, fb_data fill)
{
    rrect(x + 1, y + 2, w, h, 3, c_shadow);
    rrect(x, y, w, h, 3, c_brown);
    rrect(x + 1, y + 1, w - 2, h - 2, 2, fill);
}

static int text_w(const char *s) { int w, h; rb->lcd_getstringsize(s, &w, &h); return w; }
static void text(int x, int y, const char *s, fb_data c) { rb->lcd_set_foreground(c); rb->lcd_putsxy(x, y, s); }
static void text_c(int cx_, int y, const char *s, fb_data c) { text(cx_ - text_w(s) / 2, y, s, c); }

static void gfx_init(void)
{
    struct viewport *vp;
    int w;
    rb->lcd_set_viewport(NULL);
    vp = *rb->screens[SCREEN_MAIN]->current_viewport;
    fbp = vp->buffer->fb_ptr;
    stride = vp->buffer->stride;
    rb->lcd_setfont(FONT_SYSFIXED);
    rb->lcd_set_drawmode(DRMODE_FG);
    rb->lcd_getstringsize("Wy", &w, &font_h);
    for (int i = 0; i < 16; i++) pal[i] = rgb(pal_rgb[i]);
    c_orange = pal[1]; c_cream = pal[2]; c_brown = pal[0]; c_green = pal[3]; c_navy = pal[4]; c_pink = pal[5];
    c_shadow = rgb(0xc9a890); c_sel = rgb(0xfbc78a); c_white = pal[6]; c_chk1 = rgb(0xf3e6d2); c_chk2 = rgb(0xe3d2b8);
}

static fb_data col_of(int idx, int x, int y)       /* palette colour, checker for transparent */
{
    return idx >= CLR ? (((x + y) & 1) ? c_chk1 : c_chk2) : pal[idx];
}

static void draw_canvas(void)
{
    frame(CX0 - 2, CY0 - 2, N * ZOOM + 4, N * ZOOM + 4, c_brown);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            rect(CX0 + x * ZOOM, CY0 + y * ZOOM, ZOOM, ZOOM, col_of(cv[y * N + x], x, y));
    if (mirror)
        for (int y = 0; y < N * ZOOM; y += 3)
            rect(CX0 + N * ZOOM / 2, CY0 + y, 1, 2, c_orange);
    int px = CX0 + cx * ZOOM, py = CY0 + cy * ZOOM;
    frame(px - 2, py - 2, ZOOM + 4, ZOOM + 4, mode == M_PAINT ? c_orange : mode == M_ERASE ? c_pink : c_white);
    frame(px - 3, py - 3, ZOOM + 6, ZOOM + 6, c_brown);
}

/* ------------------------------------------------------------------- input */

enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_REP = 0x100 };

static int getkey(int tmo)
{
    long ev = rb->button_get_w_tmo(tmo < 1 ? 1 : tmo);
    if (ev == BUTTON_NONE) return K_NONE;
    if (ev & SYS_EVENT) {
        if (rb->default_event_handler(ev) == SYS_USB_CONNECTED) {
            usb_hit = true;
            want_exit = true;
        }
        return K_NONE;
    }
    if (ev & BUTTON_REL) return K_NONE;
    int rep = (ev & BUTTON_REPEAT) ? K_REP : 0;
    switch (ev & ~BUTTON_REPEAT) {
    case BUTTON_UP:     return K_UP | rep;
    case BUTTON_DOWN:   return K_DOWN | rep;
    case BUTTON_LEFT:   return K_LEFT | rep;
    case BUTTON_RIGHT:  return K_RIGHT | rep;
    case BUTTON_SELECT: return rep ? K_NONE : K_OK;
    }
    return K_NONE;
}

/* --------------------------------------------------------------- canvas ops */

static void snapshot(void)
{
    rb->memcpy(undo_b, cv, sizeof(cv));
    have_undo = true;
}

static void stamp(int x, int y, int c)
{
    if (cv[y * N + x] != c) dirty = true;
    cv[y * N + x] = c;
    if (mirror) cv[y * N + (N - 1 - x)] = c;
}

static void move_cursor(int dx, int dy, int steps)
{
    if (mode != M_MOVE && *rb->current_tick - last_move > HZ / 3)
        snapshot();                                     /* a new stroke starts after a pause */
    for (int i = 0; i < steps; i++) {
        int nx = cx + dx, ny = cy + dy;
        if (nx < 0 || nx >= N || ny < 0 || ny >= N) break;
        cx = nx; cy = ny;
        if (mode != M_MOVE) stamp(cx, cy, mode == M_ERASE ? CLR : cur);
    }
    last_move = *rb->current_tick;
}

static void fill_at(int x, int y, int c)
{
    static uint16_t stk[N * N];
    int sp = 0, target = cv[y * N + x];
    if (target == c) return;
    cv[y * N + x] = c;
    stk[sp++] = y * N + x;
    while (sp) {
        int p = stk[--sp], px = p % N, py = p / N;
        static const int8_t d[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
        for (int i = 0; i < 4; i++) {
            int nx = px + d[i][0], ny = py + d[i][1];
            if (nx < 0 || nx >= N || ny < 0 || ny >= N || cv[ny * N + nx] != target) continue;
            cv[ny * N + nx] = c;
            stk[sp++] = ny * N + nx;
        }
    }
    dirty = true;
}

static void tpl_expand(int t, uint8_t *dst)
{
    static const uint8_t map[4] = { CLR, 0, 4, 5 };    /* clear, outline, eye, pink */
    for (int i = 0; i < N * N; i++)
        dst[i] = map[(tpl_data[t][i >> 2] >> ((i & 3) * 2)) & 3];
}

/* ------------------------------------------------------------------- files */

static void slot_path(int s, char *b, int n)
{
    rb->snprintf(b, n, DESIGN_DIR "/d%d.raw", s);
}

static uint16_t to565(uint32_t c)
{
    return (uint16_t)(((c >> 19) & 31) << 11 | ((c >> 10) & 63) << 5 | ((c >> 3) & 31));
}

static bool read_design(int s, uint8_t *dst)
{
    uint8_t raw[N * N * 2];
    char p[40];
    slot_path(s, p, sizeof(p));
    int fd = rb->open(p, O_RDONLY);
    if (fd < 0) return false;
    ssize_t n = rb->read(fd, raw, sizeof(raw));
    rb->close(fd);
    if (n != (ssize_t)sizeof(raw)) return false;
    for (int i = 0; i < N * N; i++) {
        uint16_t v = raw[i * 2] | raw[i * 2 + 1] << 8;
        if (v == 0xF81F) { dst[i] = CLR; continue; }
        int r = ((v >> 11) & 31) << 3 | ((v >> 13) & 7), g = ((v >> 5) & 63) << 2 | ((v >> 9) & 3), b = (v & 31) << 3 | ((v >> 2) & 7);
        int best = 0, bd = 1 << 30;
        for (int k = 0; k < 16; k++) {
            int dr = r - (int)(pal_rgb[k] >> 16), dg = g - (int)((pal_rgb[k] >> 8) & 255), db = b - (int)(pal_rgb[k] & 255);
            int d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = k; }
        }
        dst[i] = best;
    }
    return true;
}

static bool write_design(int s)
{
    uint8_t raw[N * N * 2];
    char p[40];
    for (int i = 0; i < N * N; i++) {
        uint16_t v = cv[i] >= CLR ? 0xF81F : to565(pal_rgb[cv[i]]);
        raw[i * 2] = v & 255;
        raw[i * 2 + 1] = v >> 8;
    }
    rb->mkdir("/.rockbox");
    rb->mkdir(WOOD_DIR);
    rb->mkdir(DESIGN_DIR);
    slot_path(s, p, sizeof(p));
    int fd = rb->open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return false;
    ssize_t n = rb->write(fd, raw, sizeof(raw));
    rb->close(fd);
    return n == (ssize_t)sizeof(raw);
}

static void scan_slots(void)
{
    for (int s = 0; s < SLOTS; s++)
        slot_ok[s] = read_design(s, slotcv[s]);
}

static void write_result(void)
{
    char b[64];
    int nd = 0;
    for (int i = 0; i < SLOTS; i++) nd += slot_ok[i];
    rb->mkdir("/.rockbox");
    rb->mkdir(WOOD_DIR);
    int fd = rb->open(RESULT_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return;
    int n = rb->snprintf(b, sizeof(b), "coins=0\nhappy=%d\ngame=studio\ndesigns=%d\n",
                         saved_any ? 10 : 0, nd);
    rb->write(fd, b, n);
    rb->close(fd);
}

/* ----------------------------------------------------------------- screens */

static void draw_main(void)
{
    static const char *const mn[3] = { "Move", "Paint", "Erase" };
    char b[24];
    rect(0, 0, W, H, c_cream);
    rect(0, 0, W, 12, c_brown);
    text(3, 2, "Pixel Studio", c_sel);
    rb->snprintf(b, sizeof(b), "%d,%d", cx, cy);
    text(W - 3 - text_w(b), 2, b, c_cream);
    draw_canvas();
    /* status: colour, mode, mirror, preview */
    rrect(6, 118, 22, 22, 2, c_brown);
    for (int y = 0; y < 20; y++)
        for (int x = 0; x < 20; x++)
            fbp[(119 + y) * stride + 7 + x] = col_of(cur, x >> 2, y >> 2);
    text(32, 119, mn[mode], c_brown);
    text(32, 129, mirror ? "Mirror on" : "Mirror off", mirror ? c_orange : c_shadow);
    text(32, 139, dirty ? "edited" : "saved", dirty ? c_shadow : c_green);
    text_c(52, 150, "SELECT: menu", c_navy);
    frame(88, 116, 36, 36, c_brown);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            fbp[(118 + y) * stride + 90 + x] = col_of(cv[y * N + x], x, y);
}

static void message(const char *s)
{
    int w = text_w(s) + 16;
    panel((W - w) / 2, 68, w, 22, c_cream);
    text_c(W / 2, 74, s, c_brown);
    rb->lcd_update();
    rb->sleep(HZ);
}

/* popup list; items[i] drawn as given. returns index. */
static int popup(const char *title, const char *const *items, int n, int *sel, void (*extra)(int i, int y))
{
    int rowh = 11, h = 20 + n * rowh, y = (H - h) / 2;
    for (;;) {
        draw_main();
        panel(8, y, W - 16, h, c_cream);
        text_c(W / 2, y + 4, title, c_orange);
        for (int i = 0; i < n; i++) {
            int iy = y + 16 + i * rowh;
            if (i == *sel) rrect(12, iy, W - 24, rowh, 2, c_sel);
            text(18, iy + (rowh - font_h) / 2, items[i], c_brown);
            if (extra) extra(i, iy);
        }
        rb->lcd_update();
        int k = getkey(HZ) & ~K_REP;
        if (want_exit) return -1;
        if (k == K_UP) *sel = (*sel + n - 1) % n;
        else if (k == K_DOWN) *sel = (*sel + 1) % n;
        else if (k == K_OK) return *sel;
    }
}

static bool confirm(const char *q)
{
    static const char *const yn[2] = { "No", "Yes" };
    int sel = 0;
    return popup(q, yn, 2, &sel, NULL) == 1;
}

static void pal_swatch(int idx, int x, int y, int s)
{
    for (int j = 0; j < s; j++)
        for (int i = 0; i < s; i++)
            fbp[(y + j) * stride + x + i] = col_of(idx, i >> 2, j >> 2);
}

static void pick_colour(void)
{
    int sel = cur;
    for (;;) {
        draw_main();
        panel(6, 34, W - 12, 78, c_cream);
        text_c(W / 2, 38, "Colour", c_orange);
        for (int i = 0; i <= CLR; i++) {
            int x = 12 + (i % 6) * 18, y = 50 + (i / 6) * 19;
            frame(x - 1, y - 1, 18, 18, i == sel ? c_orange : c_brown);
            if (i == sel) frame(x - 2, y - 2, 20, 20, c_orange);
            pal_swatch(i, x, y, 16);
        }
        rb->lcd_update();
        int k = getkey(HZ) & ~K_REP;
        if (want_exit) return;
        if (k == K_LEFT && sel > 0) sel--;
        else if (k == K_RIGHT && sel < CLR) sel++;
        else if (k == K_UP && sel >= 6) sel -= 6;
        else if (k == K_DOWN && sel + 6 <= CLR) sel += 6;
        else if (k == K_OK) { cur = sel; return; }
    }
}

/* thumbnail (16x16) of a 32x32 index image, keeping outline pixels */
static void thumb(const uint8_t *src, int x, int y)
{
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            int v = CLR;
            for (int q = 0; q < 4 && v == CLR; q++)
                v = src[(j * 2 + (q >> 1)) * N + i * 2 + (q & 1)];
            fbp[(y + j) * stride + x + i] = col_of(v, i, j);
        }
}

/* grid browser: n items plus a final "Back" cell. mode_tpl: items are templates, else save slots.
 * returns the item, or -1 for Back. */
static int browse(const char *title, int n, int cols, bool tpl, int start)
{
    static uint8_t tb[N * N];
    int sel = start, cw = (W - 8) / cols;
    for (;;) {
        rect(0, 0, W, H, c_cream);
        rect(0, 0, W, 12, c_brown);
        text_c(W / 2, 2, title, c_sel);
        for (int i = 0; i <= n; i++) {
            int x = 4 + (i % cols) * cw, y = 16 + (i / cols) * 30;
            if (i == sel) rrect(x, y, cw - 1, 29, 2, c_sel);
            if (i < n) {
                char l[12];
                if (tpl) { tpl_expand(i, tb); thumb(tb, x + (cw - 17) / 2, y + 2); rb->snprintf(l, sizeof(l), "%d", i + 1); }
                else {
                    if (slot_ok[i]) thumb(slotcv[i], x + (cw - 17) / 2, y + 2);
                    else rect(x + (cw - 17) / 2, y + 2, 16, 16, c_chk2);
                    rb->snprintf(l, sizeof(l), "d%d", i);
                }
                frame(x + (cw - 17) / 2 - 1, y + 1, 18, 18, c_brown);
                text_c(x + cw / 2, y + 20, l, c_brown);
            } else {
                text_c(x + cw / 2, y + 8, "Back", c_brown);
            }
        }
        /* detail strip */
        panel(4, 110, W - 8, 46, c_cream);
        if (sel < n) {
            char l[28];
            frame(86, 114, 36, 36, c_brown);
            if (tpl) tpl_expand(sel, tb);
            const uint8_t *src = tpl ? tb : slotcv[sel];
            if (tpl || slot_ok[sel])
                for (int y = 0; y < N; y++)
                    for (int x = 0; x < N; x++)
                        fbp[(116 + y) * stride + 88 + x] = col_of(src[y * N + x], x, y);
            else
                rect(88, 116, 32, 32, c_chk2);
            if (tpl) rb->snprintf(l, sizeof(l), "%s", tpl_names[sel]);
            else rb->snprintf(l, sizeof(l), "Slot d%d", sel);
            text(10, 116, l, c_orange);
            if (!tpl) text(10, 128, slot_ok[sel] ? "saved design" : "empty", c_brown);
            else text(10, 128, "outline base", c_brown);
            text(10, 142, "SELECT: pick", c_navy);
        } else {
            text(10, 124, "Back to the", c_brown);
            text(10, 134, "canvas", c_brown);
        }
        rb->lcd_update();
        int k = getkey(HZ) & ~K_REP;
        if (want_exit) return -1;
        if (k == K_LEFT) sel = (sel + n) % (n + 1);
        else if (k == K_RIGHT) sel = (sel + 1) % (n + 1);
        else if (k == K_UP && sel >= cols) sel -= cols;
        else if (k == K_DOWN && sel + cols <= n) sel += cols;
        else if (k == K_DOWN && sel + cols > n && sel < n) sel = n;
        else if (k == K_OK) return sel < n ? sel : -1;
    }
}

static void colour_chip(int i, int y)
{
    if (i == 5) {
        frame(W - 36, y + 1, 14, 9, c_brown);
        for (int j = 0; j < 7; j++)
            for (int k = 0; k < 12; k++)
                fbp[(y + 2 + j) * stride + W - 35 + k] = col_of(cur, k >> 2, j >> 2);
    }
}

/* returns true to quit */
static bool tool_menu(void)
{
    char mirr[16], tool[3][16];
    const char *items[12];
    static const char *const nm[3] = { "Move", "Paint", "Erase" };
    for (;;) {
        for (int i = 0; i < 3; i++)
            rb->snprintf(tool[i], sizeof(tool[i]), "%c %s", mode == i ? '*' : ' ', nm[i]);
        rb->snprintf(mirr, sizeof(mirr), "Mirror: %s", mirror ? "on" : "off");
        items[0] = tool[0]; items[1] = tool[1]; items[2] = tool[2]; items[3] = "Fill";
        items[4] = mirr; items[5] = "Colour"; items[6] = "Template"; items[7] = "Undo";
        items[8] = "Save"; items[9] = "Load"; items[10] = "Clear"; items[11] = "Quit";
        int s = popup("Tools", items, 12, &menu_sel, colour_chip);
        if (s < 0) return true;
        switch (s) {
        case 0: mode = M_MOVE; return false;
        case 1: mode = M_PAINT; snapshot(); stamp(cx, cy, cur); last_move = *rb->current_tick; return false;
        case 2: mode = M_ERASE; snapshot(); stamp(cx, cy, CLR); last_move = *rb->current_tick; return false;
        case 3:
            snapshot();
            fill_at(cx, cy, cur);
            if (mirror) fill_at(N - 1 - cx, cy, cur);
            return false;
        case 4: mirror = !mirror; break;
        case 5: pick_colour(); break;
        case 6: {
            int t = browse("Templates", 10, 5, true, 0);
            if (t >= 0) { snapshot(); tpl_expand(t, cv); dirty = true; return false; }
            break;
        }
        case 7:
            if (have_undo) {
                uint8_t tmp[N * N];
                rb->memcpy(tmp, cv, sizeof(tmp)); rb->memcpy(cv, undo_b, sizeof(cv)); rb->memcpy(undo_b, tmp, sizeof(tmp));
                dirty = true;
            }
            return false;
        case 8: {
            scan_slots();
            int t = browse("Save to slot", SLOTS, 4, false, 0);
            if (t >= 0) {
                if (write_design(t)) {
                    char m[24];
                    saved_any = true; dirty = false;
                    rb->snprintf(m, sizeof(m), "Saved d%d", t);
                    message(m);
                } else {
                    message("Could not save");
                }
                return false;
            }
            break;
        }
        case 9: {
            scan_slots();
            int t = browse("Load a design", SLOTS, 4, false, 0);
            if (t >= 0) {
                if (slot_ok[t]) { snapshot(); rb->memcpy(cv, slotcv[t], sizeof(cv)); dirty = false; return false; }
                message("That slot is empty");
            }
            break;
        }
        case 10:
            if (confirm("Clear canvas?")) { snapshot(); rb->memset(cv, CLR, sizeof(cv)); dirty = true; return false; }
            break;
        case 11:
            if (!dirty || confirm("Quit unsaved?")) return true;
            break;
        }
        if (want_exit) return true;
    }
}

enum plugin_status plugin_start(const void *param)
{
    (void)param;
    gfx_init();
    rb->memset(cv, CLR, sizeof(cv));
    rb->button_clear_queue();
    for (;;) {
        draw_main();
        rb->lcd_update();
        int k = getkey(HZ);
        int b = k & ~K_REP, n = (k & K_REP) ? 3 : 1;
        if (want_exit) break;
        if (b == K_LEFT) move_cursor(-1, 0, n);
        else if (b == K_RIGHT) move_cursor(1, 0, n);
        else if (b == K_UP) move_cursor(0, -1, n);
        else if (b == K_DOWN) move_cursor(0, 1, n);
        else if (b == K_OK && tool_menu()) break;
    }
    write_result();
    return usb_hit ? PLUGIN_USB_CONNECTED : PLUGIN_OK;
}
