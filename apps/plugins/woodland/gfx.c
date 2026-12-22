/* Drawing: indexed sprites, scaled pets, rounded panels, scenery. */
#include "woodland.h"

fb_data col_orange, col_cream, col_brown, col_green, col_navy, col_pink, col_shadow,
        col_sky, col_white, col_grey, col_sel;
int font_h = 8;

static fb_data *fbp;
static int stride;
static fb_data item_pal[16], logo_pal[16];
static fb_data pet32[32 * 32];                    /* composed pet, 0 = clear */

fb_data gfx_rgb(uint32_t c)
{
    return LCD_RGBPACK((c >> 16) & 255, (c >> 8) & 255, c & 255);
}

void gfx_init(void)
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
    col_orange = gfx_rgb(0xee8a3c); col_cream = gfx_rgb(0xfff4e4); col_brown = gfx_rgb(0x5c2c1e);
    col_green = gfx_rgb(0x3c9650);  col_navy = gfx_rgb(0x2c3268);  col_pink = gfx_rgb(0xf4a9b8);
    col_shadow = gfx_rgb(0xc9a890); col_sky = gfx_rgb(0xbfdcf0);  col_white = gfx_rgb(0xffffff);
    col_grey = gfx_rgb(0x9a8a80); col_sel = gfx_rgb(0xfbc78a);
    for (int i = 0; i < 16; i++) {
        item_pal[i] = gfx_rgb(wg_item_pal[i]);
        logo_pal[i] = gfx_rgb(wg_logo_pal[i]);
    }
}

void gfx_update(void) { rb->lcd_update(); }

void gfx_rect(int x, int y, int w, int h, fb_data c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > WG_W) w = WG_W - x;
    if (y + h > WG_H) h = WG_H - y;
    for (int j = 0; j < h; j++) {
        fb_data *p = fbp + (y + j) * stride + x;
        for (int i = 0; i < w; i++)
            p[i] = c;
    }
}

/* filled rectangle with the corners cut round (r = 1..3) */
void gfx_rrect(int x, int y, int w, int h, int r, fb_data c)
{
    static const signed char cut[4][3] = { {0}, {1}, {2, 1}, {3, 1, 1} };
    gfx_rect(x, y + r, w, h - 2 * r, c);
    for (int i = 0; i < r; i++) {
        int inset = cut[r][i];
        gfx_rect(x + inset, y + i, w - 2 * inset, 1, c);
        gfx_rect(x + inset, y + h - 1 - i, w - 2 * inset, 1, c);
    }
}

/* soft-shadowed rounded panel with a brown border */
void gfx_panel(int x, int y, int w, int h, fb_data fill)
{
    gfx_rrect(x + 1, y + 2, w, h, 3, col_shadow);
    gfx_rrect(x, y, w, h, 3, col_brown);
    gfx_rrect(x + 1, y + 1, w - 2, h - 2, 2, fill);
}

int gfx_text_w(const char *s)
{
    int w, h;
    rb->lcd_getstringsize(s, &w, &h);
    return w;
}

void gfx_text(int x, int y, const char *s, fb_data c)
{
    rb->lcd_set_foreground(c);
    rb->lcd_putsxy(x, y, s);
}

void gfx_text_c(int cx, int y, const char *s, fb_data c)
{
    gfx_text(cx - gfx_text_w(s) / 2, y, s, c);
}

static inline int nib(const struct wg_img *im, int x, int y)
{
    uint8_t b = im->d[y * ((im->w + 1) >> 1) + (x >> 1)];
    return (x & 1) ? (b & 15) : (b >> 4);
}

void gfx_img(const struct wg_img *im, const fb_data *pal, int x, int y)
{
    for (int j = 0; j < im->h; j++) {
        if (y + j < 0 || y + j >= WG_H)
            continue;
        for (int i = 0; i < im->w; i++) {
            int v = nib(im, i, j);
            if (v && x + i >= 0 && x + i < WG_W)
                fbp[(y + j) * stride + x + i] = pal[v];
        }
    }
}

void gfx_icon(int icon, int x, int y) { gfx_img(&wg_icon[icon], item_pal, x, y); }
void gfx_logo(int x, int y) { gfx_img(&wg_logo, logo_pal, x, y); }

/* put a layer into the 32x32 pet buffer */
static void layer(const struct wg_img *im, const fb_data *pal, int ax, int ay)
{
    for (int j = 0; j < im->h; j++)
        for (int i = 0; i < im->w; i++) {
            int v = nib(im, i, j), X = ax + i, Y = ay + j;
            if (v && X >= 0 && X < 32 && Y >= 0 && Y < 32)
                pet32[Y * 32 + X] = pal[v];
        }
}

static uint32_t mulc(uint32_t c, int f)           /* f in 1/256 */
{
    return ((((c >> 16) & 255) * f >> 8) << 16) | ((((c >> 8) & 255) * f >> 8) << 8) | ((c & 255) * f >> 8);
}

static uint32_t mixc32(uint32_t a, uint32_t b, int t)   /* t in 1/256 */
{
    uint32_t r = 0;
    for (int sh = 16; sh >= 0; sh -= 8)
        r |= (((((a >> sh) & 255) * (256 - t)) + (((b >> sh) & 255) * t)) >> 8) << sh;
    return r;
}

/* the 16-colour palette of a pet: species colours + eye colour */
static void make_pal(fb_data *p, const struct look *l)
{
    const uint32_t *q = wg_pal4[l->species][l->variant];
    uint32_t m = q[0], eye = wg_eye[l->eye];
    p[0] = 0;
    p[1] = gfx_rgb(mixc32(mulc(m, 128), 0x6a3e30, 90));
    p[2] = gfx_rgb(m);
    p[3] = gfx_rgb(mulc(m, 205));
    p[4] = gfx_rgb(q[1]);
    p[5] = gfx_rgb(mulc(eye, 205));
    p[6] = gfx_rgb(q[2]);
    p[7] = gfx_rgb(q[3]);
    p[8] = gfx_rgb(0xffffff);
    p[9] = gfx_rgb(mulc(eye, 82));
    p[10] = gfx_rgb(mixc32(eye, 0xffffff, 115));
    p[11] = gfx_rgb(mixc32(m, q[3], 140));
    for (int i = 12; i < 16; i++)
        p[i] = p[2];
}

/* markings: recolour pieces of the main body colour (0 none, 1 spots, 2 stripes, 3 patch) */
static void marks(int kind, fb_data main_c, fb_data mark_c)
{
    static const int8_t spot[][2] = { {9, 6}, {21, 5}, {15, 4}, {6, 13}, {25, 12}, {12, 25}, {19, 26}, {3, 20}, {28, 21} };
    if (!kind)
        return;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            if (pet32[y * 32 + x] != main_c)
                continue;
            bool on = false;
            if (kind == 1) {
                for (unsigned k = 0; k < sizeof(spot) / 2; k++)
                    if (x >= spot[k][0] && x < spot[k][0] + 2 && y >= spot[k][1] && y < spot[k][1] + 2)
                        on = true;
            } else if (kind == 2) {
                on = (y < 10 && (x == 13 || x == 16 || x == 19)) || (y >= 23 && (y % 4) == 0)
                     || (x > 23 && y > 14 && ((x + y) % 4) == 0);
            } else {
                int dx = x - 22, dy = y - 14;
                on = dx * dx + dy * dy <= 30;
            }
            if (on)
                pet32[y * 32 + x] = mark_c;
        }
}

void gfx_swatch(int x, int y, int sp, int var)
{
    gfx_rrect(x, y, 10, 10, 2, col_brown);
    gfx_rrect(x + 1, y + 1, 8, 8, 1, gfx_rgb(wg_pal4[sp][var][0]));
    gfx_rect(x + 2, y + 6, 6, 2, gfx_rgb(wg_pal4[sp][var][1]));
}

/* ---- custom designs from Pixel Studio: 32x32 RGB565 little-endian, 0xF81F = clear ---- */
static fb_data design_px[32 * 32];
static int design_loaded = -1;             /* which design design_px holds, -1 none */

void gfx_design_changed(void) { design_loaded = -1; }

static bool design_path(int n, char *buf, size_t len)
{
    return rb->snprintf(buf, len, DESIGN_DIR "/d%d.raw", n - 1) > 0;
}

unsigned gfx_designs_present(void)
{
    char p[40];
    unsigned m = 0;
    for (int i = 1; i <= N_DESIGNS; i++)
        if (design_path(i, p, sizeof(p)) && rb->file_exists(p))
            m |= 1u << (i - 1);
    return m;
}

static bool load_design(int n)
{
    uint8_t row[64];
    char p[40];
    if (design_loaded == n)
        return true;
    if (!design_path(n, p, sizeof(p)))
        return false;
    int fd = rb->open(p, O_RDONLY);
    if (fd < 0)
        return false;
    for (int y = 0; y < 32; y++) {
        if (rb->read(fd, row, sizeof(row)) != (ssize_t)sizeof(row)) {
            rb->close(fd);
            return false;
        }
        for (int x = 0; x < 32; x++) {
            unsigned v = row[2 * x] | (row[2 * x + 1] << 8);
            fb_data c = 0;
            if (v != 0xF81F) {
                int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
                c = LCD_RGBPACK((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
                if (!c)
                    c = LCD_RGBPACK(8, 8, 8);
            }
            design_px[y * 32 + x] = c;
        }
    }
    rb->close(fd);
    design_loaded = n;
    return true;
}

/* compose the pet into pet32 (32x32, 0 = clear) */
static void compose(const struct look *l, int face, bool egg)
{
    fb_data pal[16];
    int sp = l->species;
    bool custom = !egg && l->design && load_design(l->design);
    make_pal(pal, l);
    rb->memset(pet32, 0, sizeof(pet32));
    if (egg) {
        layer(&wg_egg, pal, 0, 0);
        return;
    }
    if (custom) {
        rb->memcpy(pet32, design_px, sizeof(pet32));      /* drawn by the player: no face overlay */
    } else {
        layer(&wg_body[sp][l->style & 1], pal, 0, 0);
        marks(l->mark, pal[2], pal[11]);
    }
    static const uint8_t order[N_WEAR_SLOTS] = { SL_OUTFIT, SL_NECK, SL_FACE, SL_HEAD, SL_HELD };
    for (int k = 0; k < N_WEAR_SLOTS; k++) {
        if (order[k] == SL_FACE && !custom) {
            layer(&wg_face[face], pal, wg_face_at[sp][0], wg_face_at[sp][1]);
            if (wg_face_mouth[sp])
                layer(&wg_mouth[face], pal, wg_face_at[sp][0], wg_face_at[sp][1]);
        }
        int w = l->worn[order[k]];
        if (!w)
            continue;
        int i = w - 1;
        if (i >= IT_FLAG0) {                              /* pride flag: own colours, 2-frame wave */
            int f = i - IT_FLAG0;
            fb_data fp[16];
            for (int c = 0; c < 16; c++)
                fp[c] = gfx_rgb(wg_flag_pal[f][c]);
            layer(((*rb->current_tick / (HZ / 3)) & 1) ? &wg_flag_b[f] : &wg_item[i], fp,
                  wg_item_at[sp][i][0], wg_item_at[sp][i][1]);
        } else {
            layer(&wg_item[i], item_pal, wg_item_at[sp][i][0], wg_item_at[sp][i][1]);
        }
    }
}

/* a wearable at double size; silhouette = one dark colour (not found yet) */
void gfx_item(int item, int x, int y, bool sil)
{
    const struct wg_img *im = &wg_item[item];
    for (int j = 0; j < im->h; j++)
        for (int i = 0; i < im->w; i++) {
            int v = nib(im, i, j);
            if (v)
                gfx_rect(x + 2 * i, y + 2 * j, 2, 2, sil ? col_shadow : item_pal[v]);
        }
}

/* room decorations (item + 1, 0 = none) drawn on the screen behind the pet */
void gfx_room(int hang, int floor)
{
    int w[2] = { hang, floor };
    for (int k = 0; k < 2; k++)
        if (w[k] > 0 && w[k] <= N_ITEMS)
            gfx_img(&wg_item[w[k] - 1], item_pal, wg_room_at[w[k] - 1][0], wg_room_at[w[k] - 1][1]);
}

void gfx_pet(int x, int y, int size, const struct look *l, int face, bool egg)
{
    compose(l, face, egg);
    for (int dy = 0; dy < size; dy++) {
        int Y = y + dy;
        if (Y < 0 || Y >= WG_H)
            continue;
        const fb_data *row = pet32 + (dy * 32 / size) * 32;
        for (int dx = 0; dx < size; dx++) {
            int X = x + dx;
            fb_data v = row[dx * 32 / size];
            if (v && X >= 0 && X < WG_W)
                fbp[Y * stride + X] = v;
        }
    }
}

/* the composed pet for other games, one row at a time: 32 pixels RGB565
 * little-endian (64 bytes), 0xF81F = clear. Call gfx_pet_raw_begin first. */
void gfx_pet_raw_begin(const struct look *l) { compose(l, FACE_HAPPY, false); }

void gfx_pet_raw_row(int y, uint8_t *out)
{
    for (int x = 0; x < 32; x++) {
        unsigned v = 0xF81F;
        if (pet32[y * 32 + x]) {
            v = pet32[y * 32 + x];
#if LCD_PIXELFORMAT == RGB565SWAPPED
            v = ((v >> 8) | (v << 8)) & 0xffff;
#endif
        }
        out[2 * x] = v & 255;
        out[2 * x + 1] = v >> 8;
    }
}

void gfx_bar(int x, int y, int w, int h, int val, int max, fb_data c)
{
    int f = (w - 2) * val / max;
    gfx_rrect(x, y, w, h, 1, col_brown);
    gfx_rect(x + 1, y + 1, w - 2, h - 2, col_cream);
    if (f > 0)
        gfx_rect(x + 1, y + 1, f, h - 2, c);
}

static void pine(int cx, int base, int h, fb_data c)
{
    for (int i = 0; i < h; i++) {
        int half = 1 + i * (h / 4 + 2) / h;
        gfx_rect(cx - half, base - h + i, half * 2 + 1, 1, c);
    }
}

static fb_data mixc(uint32_t a, uint32_t b, int t, int n)
{
    int r = (((a >> 16) & 255) * (n - t) + ((b >> 16) & 255) * t) / n;
    int g = (((a >> 8) & 255) * (n - t) + ((b >> 8) & 255) * t) / n;
    int bl = ((a & 255) * (n - t) + (b & 255) * t) / n;
    return LCD_RGBPACK(r, g, bl);
}

void gfx_scene(bool night)
{
    uint32_t top = night ? 0x1c2048 : 0xbfdcf0, bot = night ? 0x5a4a78 : 0xfde4c8;
    for (int y = 0; y < 104; y += 4)
        gfx_rect(0, y, WG_W, 4, mixc(top, bot, y, 104));
    fb_data far = night ? gfx_rgb(0x2a3a58) : gfx_rgb(0x8fb89a);
    fb_data near = night ? gfx_rgb(0x1e3a40) : gfx_rgb(0x4c9a62);
    for (int i = 0; i < 9; i++)
        pine(8 + i * 15, 96, 26 + (i * 7) % 9, far);
    for (int i = 0; i < 5; i++)
        pine(-2 + i * 33, 100, 34 + (i * 5) % 8, near);
    gfx_rect(0, 98, WG_W, WG_H - 98, night ? gfx_rgb(0x2a5a40) : gfx_rgb(0x7cc06a));
    gfx_rect(0, 98, WG_W, 2, night ? gfx_rgb(0x346a4a) : gfx_rgb(0x98d482));
    for (int i = 0; i < 14; i++)
        gfx_rect((i * 37) % 124 + 2, 104 + (i * 11) % 30, 2, 1,
                 night ? gfx_rgb(0x3a7a58) : gfx_rgb(0x98d482));
    if (night) {
        for (int i = 0; i < 10; i++)
            gfx_rect((i * 53) % 124 + 2, (i * 29) % 50 + 4, 1, 1, col_cream);
        gfx_rrect(100, 10, 9, 9, 3, col_cream);
    }
}
