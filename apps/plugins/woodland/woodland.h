/* Fox's Woodland Friends: a small virtual-pet game for the YP3 (Rockbox plugin).
 * Original code and art, GPL-2.0-or-later like the rest of the tree. */
#ifndef WOODLAND_H
#define WOODLAND_H
#include "plugin.h"
#include "art.h"

#define SAVE_DIR   "/.rockbox/woodland"
#define SAVE_PATH  SAVE_DIR "/save.dat"
#define SAVE_MAGIC 0x574f4f44u /* "WOOD" */
#define SAVE_VERSION 3         /* v1 and v2 saves are migrated on load */

/* the game is linked into the core: keep its global names out of the way */
#define sv wg_sv
#define items wg_items
#define font_h wg_font_h
#define run_list wg_run_list
#define DESIGN_DIR "/.rockbox/woodland/designs"
#define N_DESIGNS 8

#define NAME_LEN 8
#define NEED_MAX 1000

enum { N_HUNGER, N_HAPPY, N_ENERGY, N_CLEAN, N_COUNT };
enum { ST_EGG, ST_BABY, ST_CHILD, ST_TEEN, ST_ADULT };
enum { FOOD_BERRY, FOOD_CAKE, FOOD_HONEY, N_FOOD };
enum { SL_OUTFIT, SL_NECK, SL_HEAD, SL_FACE, SL_HELD, N_SLOTS };

/* how a pet looks: everything the customise screen edits */
struct look {
    uint8_t species, variant, eye, mark, style;
    uint8_t worn[N_SLOTS];       /* per slot: 0 = nothing, else item index + 1 */
    uint8_t design;              /* 0 = the animal, 1..8 = Pixel Studio design dN-1.raw */
};

struct wg_save {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time;          /* RTC seconds at the last save, 0 = unknown */
    uint32_t age_min;            /* minutes of life (frozen in school hours) */
    uint32_t best_score;
    uint16_t need[N_COUNT];      /* 0..NEED_MAX, in tenths of a point */
    uint16_t coins;
    uint16_t owned;              /* bit n = wearable n owned */
    struct look look;
    uint8_t  food[N_FOOD];
    uint8_t  created, sleeping, school_on, school_from, school_to;
    char     name[NAME_LEN + 1];
    uint8_t  pad[2];
    uint16_t crc;
    uint16_t pad3;
};

extern struct wg_save sv;

struct item_def {
    uint8_t slot;
    uint8_t price;
    uint8_t unlock;              /* stage that gives it for free (0 = shop only) */
    uint8_t starter;             /* offered on the new-pet screen */
    const char *name;
};
extern const struct item_def items[N_ITEMS];

/* pet.c */
bool pet_load(void);
void pet_save(void);
void pet_new(const struct look *l, const char *name);
void pet_tick_session(void);              /* call often: advances the sim by wall minutes */
void pet_catch_up(void);                  /* once at start: apply time spent powered off */
int  pet_stage(void);
int  pet_mood(void);                      /* FACE_* for the current needs */
bool pet_school_now(void);
uint32_t rtc_now(void);                   /* 0 if the clock is not valid */
void pet_add(int need, int amount);
int  pet_unlocked(void);                  /* item index just unlocked by growing up, or -1 */
int  slot_cycle(const struct look *l, int slot, int dir, unsigned owned_mask);  /* new worn[] value */

/* gfx.c */
#define WG_W LCD_WIDTH
#define WG_H LCD_HEIGHT
void gfx_init(void);
fb_data gfx_rgb(uint32_t rgb);
void gfx_rect(int x, int y, int w, int h, fb_data c);
void gfx_rrect(int x, int y, int w, int h, int r, fb_data c);
void gfx_panel(int x, int y, int w, int h, fb_data fill);
void gfx_text(int x, int y, const char *s, fb_data c);
void gfx_text_c(int cx, int y, const char *s, fb_data c);
int  gfx_text_w(const char *s);
void gfx_img(const struct wg_img *im, const fb_data *pal, int x, int y);
void gfx_icon(int icon, int x, int y);
void gfx_logo(int x, int y);
void gfx_pet(int x, int y, int size, const struct look *l, int face, bool egg);
void gfx_swatch(int x, int y, int sp, int var);
unsigned gfx_designs_present(void);       /* bit n = design n+1 exists */
void gfx_design_changed(void);            /* forget the cached design (file may have changed) */
void gfx_pet_raw_begin(const struct look *l);   /* then rows 0..31: 32 px RGB565 LE, 0xF81F = clear */
void gfx_pet_raw_row(int y, uint8_t *out64);
void gfx_scene(bool night);
void gfx_bar(int x, int y, int w, int h, int val, int max, fb_data c);
void gfx_update(void);
extern fb_data col_orange, col_cream, col_brown, col_green, col_navy, col_pink, col_shadow,
               col_sky, col_white, col_grey, col_sel;
extern int font_h;

/* main.c helpers used by the other files */
enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_MENU };
int  wg_key(int timeout_ticks);           /* also runs ticks, autosave and system events */
int  wg_held(void);                       /* bitmask of held direction keys */
void wg_message(const char *l1, const char *l2, int ticks);

/* list helper shared with the music room */
struct li {
    char text[30];
    char right[10];
    int icon;                  /* -1 = none */
};
int  run_list(const char *title, struct li *it, int n, int top, int sel, int rowh,
              void (*extra)(int sel), bool left_is_back);

/* arcade.c */
void arcade_run(void);

/* minigame.c */
int  minigame_run(void);                  /* returns score */

/* music.c */
void music_room(void);
bool music_playing(void);
void music_stop(void);

#endif
