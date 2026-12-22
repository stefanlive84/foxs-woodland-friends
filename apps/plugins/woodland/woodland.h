/* Fox's Woodland Friends: a small virtual-pet game for the YP3 (Rockbox plugin).
 * Original code and art, GPL-2.0-or-later like the rest of the tree. */
#ifndef WOODLAND_H
#define WOODLAND_H
#include "plugin.h"
#include "art.h"
#include "island_items.h"

#define SAVE_DIR   "/.rockbox/woodland"
#define SAVE_PATH  SAVE_DIR "/save.dat"
#define SAVE_MAGIC 0x574f4f44u /* "WOOD" */
#define SAVE_VERSION 5         /* v1 to v4 saves are migrated on load */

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
enum { FOOD_BERRY, FOOD_CAKE, FOOD_HONEY, FOOD_TART, FOOD_COOKIE, FOOD_STEW, FOOD_RAINBOW, N_FOOD };
/* the first five slots are worn by the pet; hang and floor are room decorations */
enum { SL_OUTFIT, SL_NECK, SL_HEAD, SL_FACE, SL_HELD, SL_HANG, SL_FLOOR, N_SLOTS };
#define N_WEAR_SLOTS 5

/* achievements: each one is a counter reaching a goal and may unlock shop items */
enum { A_HATCH, A_CHILD, A_TEEN, A_ADULT, A_FEED10, A_FEED50, A_WASH10, A_SLEEP10, A_CATCH20, A_CATCH50,
       A_PLAY10, A_COINS200, A_COINS1000, A_BUY5, A_OWN12, A_SONGS10, A_SONGS50, A_STREAK3, A_STREAK7,
       A_BURROW3, A_TUMBLE300, A_LINES20, A_DESIGN3, A_LIKE10, A_FIND3, N_ACH };
#define A_NONE 255                 /* item or food open from the start */
#define A_ISLE 254                 /* island-only wearable: found on the isle, never sold */

/* how a pet looks: everything the customise screen edits */
struct look {
    uint8_t species, variant, eye, mark, style;
    uint8_t worn[N_SLOTS];       /* per slot: 0 = nothing, else item index + 1 */
    uint8_t design;              /* 0 = the animal, 1..8 = Pixel Studio design dN-1.raw */
};

/* an extra pet while it is not the active one (the active pet lives in the sv fields) */
struct pet_slot {
    char     name[NAME_LEN + 1];
    uint8_t  used, sleeping;
    struct look look;
    uint16_t need[N_COUNT];
    uint32_t age_min;
};

struct wg_save {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time;          /* RTC seconds at the last save, 0 = unknown */
    uint32_t age_min;            /* minutes of life (frozen in school hours) */
    uint32_t best_score;
    uint16_t need[N_COUNT];      /* 0..NEED_MAX, in tenths of a point */
    uint16_t coins;
    uint8_t  owned[8];           /* bit n = item n owned (wearables, room items, flags) */
    struct look look;
    uint8_t  food[N_FOOD];
    uint8_t  created, sleeping, school_on, school_from, school_to;
    char     name[NAME_LEN + 1];
    uint32_t ach;                /* bit n = badge n earned */
    uint32_t coins_total;        /* every coin ever earned */
    uint32_t last_day;           /* RTC day number of the last visit (streaks) */
    uint16_t feeds, washes, sleeps, plays, buys, songs, tumble, lines;
    uint8_t  streak, best_streak, burrow, designs;
    /* v5: up to 8 pets; everything above is the active pet or shared by all */
    uint8_t  n_pets, active, owned_hi[2];     /* owned_hi: item bits 64 and up */
    uint16_t likes;                           /* visits to liked biomes on the isle */
    uint8_t  finds, pad_a;                    /* island wearables found */
    struct pet_slot pets[ISLE_MAX_PETS];
    uint16_t crc;
    uint16_t pad3;
};

extern struct wg_save sv;

struct item_def {
    uint8_t slot;
    uint8_t price;
    uint8_t ach;                 /* badge that unlocks it, A_NONE = open from the start */
    uint8_t starter;             /* offered on the new-pet screen */
    const char *name;
};
extern const struct item_def items[N_ITEMS];

struct food_def {
    const char *name;
    uint8_t price, ach, icon;
    int16_t hunger, happy;
};
extern const struct food_def foods[N_FOOD];

struct ach_def {
    const char *name, *shortc, *desc;     /* badge name, short condition, full condition */
    uint8_t kind;
    uint16_t goal;
};
extern const struct ach_def achs[N_ACH];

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
int  pet_add_egg(int species);            /* new pet (an egg) in a free slot: slot, or -1 when full */
void pet_store_active_pub(void);          /* copy the active pet into its slot (for the Pets screen) */
void pet_switch(int n);                   /* make pet n the active one */
int  pet_stage_of(uint32_t age_min);
const char *wg_default_name(int species);
bool own_has(int item);
void own_set(int item);
int  own_count(void);
bool item_open(int item);                 /* owned, or its badge is earned (can be bought) */
bool food_open(int food);
void wg_add_coins(int n);                 /* adds coins (cap 999) and counts them as earned */
bool ach_has(int a);
int  ach_value(int a);                    /* progress towards the goal */
int  ach_earned(void);                    /* how many badges */
int  ach_poll(void);                      /* a badge earned since the last call (rewards given), or -1 */
void pet_count_designs(void);             /* Pixel Studio designs on the card -> Artist badge counter */
void ach_sync(void);                      /* earn silently whatever the pet state already shows */
int  ach_unlocks(int a);                  /* shop items and foods the badge opens */
void note_arcade(const char *game, int level, int score, int lines, int designs);
/* new worn[] value: next owned item of the slot, or none. only_mask: items allowed (NULL = owned) */
int  slot_cycle(const struct look *l, int slot, int dir, const uint8_t *only_mask);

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
void gfx_item(int item, int x, int y, bool silhouette);   /* a wearable at 2x, for the collection book */
void gfx_room(int hang, int floor);       /* room items (item index + 1, 0 = none) behind the pet */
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
void wg_toasts(void);                     /* show a toast for each newly earned badge */

/* list helper shared with the music room */
#define LI_LOCK (-2)
struct li {
    char text[30];
    char right[16];
    int icon;                  /* -1 = none, LI_LOCK = padlock and greyed row */
};
int  run_list(const char *title, struct li *it, int n, int top, int sel, int rowh,
              void (*extra)(int sel), bool left_is_back);

/* Tools: implemented in apps/woodland_tools/ when it is linked in; tools_stub.c has
 * weak do-nothing versions so the game always links. */
int  woodland_tools_menu(void);           /* the Tools screen; returns 1 if USB got connected */
void woodland_tools_tick(void);           /* about every 250 ms and after an arcade game */
bool woodland_tools_keep_awake(void);     /* true while an alarm or timer needs the player unit on */

/* arcade.c */
void arcade_run(void);
void arcade_explore(void);                /* launch the Woodland Isle plugin */

/* minigame.c */
int  minigame_run(void);                  /* returns score */

/* music.c */
void music_room(void);
bool music_playing(void);
void music_stop(void);
void music_poll(void);                    /* counts songs played; call often */

#endif
