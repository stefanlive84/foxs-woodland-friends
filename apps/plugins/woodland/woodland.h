/* Fox's Woodland Friends: a small virtual-pet game for the YP3 (Rockbox plugin).
 * Original code and art, GPL-2.0-or-later like the rest of the tree. */
#ifndef WOODLAND_H
#define WOODLAND_H
#include "plugin.h"
#include "art.h"

#define SAVE_DIR   "/.rockbox/woodland"
#define SAVE_PATH  SAVE_DIR "/save.dat"
#define SAVE_MAGIC 0x574f4f44u /* "WOOD" */
#define SAVE_VERSION 1

#define NAME_LEN 8
#define NEED_MAX 1000

enum { N_HUNGER, N_HAPPY, N_ENERGY, N_CLEAN, N_COUNT };
enum { ST_EGG, ST_BABY, ST_CHILD, ST_TEEN, ST_ADULT };
enum { FOOD_BERRY, FOOD_CAKE, FOOD_HONEY, N_FOOD };

struct wg_save {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time;          /* RTC seconds at the last save, 0 = unknown */
    uint32_t age_min;            /* minutes of life (frozen in school hours) */
    uint32_t best_score;
    uint16_t need[N_COUNT];      /* 0..NEED_MAX, in tenths of a point */
    uint16_t coins;
    uint8_t  species, variant, outfit, acc;   /* what is worn: 0 = none, 1..3 */
    uint8_t  owned_outfit, owned_acc;         /* bit n = item n (bit 0 = none) */
    uint8_t  food[N_FOOD];
    uint8_t  created, sleeping, school_on, school_from, school_to, pad;
    char     name[NAME_LEN + 1];
    uint8_t  pad2[3];
    uint16_t crc;
    uint16_t pad3;
};

extern struct wg_save sv;

/* pet.c */
bool pet_load(void);
void pet_save(void);
void pet_new(int species, int variant, int outfit, int acc, const char *name);
void pet_tick_session(void);              /* call often: advances the sim by wall minutes */
void pet_catch_up(void);                  /* once at start: apply time spent powered off */
int  pet_stage(void);
int  pet_mood(void);                      /* FACE_* for the current needs */
bool pet_school_now(void);
uint32_t rtc_now(void);                   /* 0 if the clock is not valid */
void pet_add(int need, int amount);

/* gfx.c */
#define WG_W LCD_WIDTH
#define WG_H LCD_HEIGHT
void gfx_init(void);
void gfx_clear(fb_data c);
fb_data gfx_rgb(uint32_t rgb);
void gfx_rect(int x, int y, int w, int h, fb_data c);
void gfx_rrect(int x, int y, int w, int h, int r, fb_data c);
void gfx_panel(int x, int y, int w, int h, fb_data fill);
void gfx_text(int x, int y, const char *s, fb_data c);
void gfx_text_c(int cx, int y, const char *s, fb_data c);
void gfx_text_sh(int x, int y, const char *s, fb_data c, fb_data sh);
int  gfx_text_w(const char *s);
void gfx_img(const struct wg_img *im, const fb_data *pal, int x, int y);
void gfx_icon(int icon, int x, int y);
void gfx_logo(int x, int y);
void gfx_pet(int x, int y, int size, int species, int variant, int outfit, int acc,
             int face, bool egg);
void gfx_scene(bool night);
void gfx_bar(int x, int y, int w, int h, int val, int max, fb_data c);
void gfx_update(void);
extern fb_data col_orange, col_cream, col_brown, col_green, col_navy, col_pink, col_shadow,
               col_sky, col_white, col_grey;
extern int font_h;

/* main.c helpers used by the mini-game */
enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_MENU };
int  wg_key(int timeout_ticks);           /* also runs ticks, autosave and system events */
int  wg_held(void);                       /* bitmask of held direction keys */
void wg_message(const char *l1, const char *l2, int ticks);

/* minigame.c */
int  minigame_run(void);                  /* returns score */

#endif
