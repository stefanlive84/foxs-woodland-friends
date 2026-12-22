/* Drawing: indexed sprites, scaled pets, rounded panels, scenery. */
#include "woodland.h"

fb_data col_orange, col_cream, col_brown, col_green, col_navy, col_pink, col_shadow,
        col_sky, col_white, col_grey;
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
    col_grey = gfx_rgb(0x9a8a80);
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

void gfx_clear(fb_data c) { gfx_rect(0, 0, WG_W, WG_H, c); }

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

void gfx_text_sh(int x, int y, const char *s, fb_data c, fb_data sh)
{
    gfx_text(x + 1, y + 1, s, sh);
    gfx_text(x, y, s, c);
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

void gfx_pet(int x, int y, int size, int sp, int var, int outfit, int acc, int face, bool egg)
{
    fb_data pal[16];
    for (int i = 0; i < 16; i++)
        pal[i] = gfx_rgb(wg_pet_pal[sp][var][i]);
    rb->memset(pet32, 0, sizeof(pet32));
    if (egg) {
        layer(&wg_egg, pal, 0, 0);
    } else {
        layer(&wg_body[sp], pal, 0, 0);
        if (outfit > 0)
            layer(&wg_outfit[outfit - 1], item_pal, wg_outfit_at[sp][outfit - 1][0],
                  wg_outfit_at[sp][outfit - 1][1]);
        layer(&wg_face[face], pal, wg_face_at[sp][0], wg_face_at[sp][1]);
        if (wg_face_mouth[sp])
            layer(&wg_mouth[face], pal, wg_face_at[sp][0], wg_face_at[sp][1]);
        if (acc > 0)
            layer(&wg_acc[acc - 1], item_pal, wg_acc_at[sp][acc - 1][0], wg_acc_at[sp][acc - 1][1]);
    }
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
