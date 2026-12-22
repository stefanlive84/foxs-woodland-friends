/* Pet state, time simulation and save file. */
#include "woodland.h"

struct wg_save sv;
static void pet_store_active(void);
void pet_store_active_pub(void) { pet_store_active(); }

#define CATCHUP_CAP_MIN  (10 * 60)     /* needs decay for at most 10 hours of power-off */
#define MAX_OFFLINE_MIN  (30 * 24 * 60)

/* minutes of life at which each stage starts: baby, child, teen, adult */
static const uint32_t stage_at[] = { 5, 12 * 60, 2 * 24 * 60, 5 * 24 * 60 };

/* order matches tools/gen_art.py (the first 16 are the original wearables, so old saves line up) */
const struct item_def items[] = {
    /* slot        price ach          starter */
    { SL_OUTFIT,   30, A_NONE,       1, "Tunic" },
    { SL_OUTFIT,   40, A_PLAY10,     0, "Overalls" },
    { SL_NECK,     20, A_NONE,       1, "Scarf" },
    { SL_NECK,      0, A_TEEN,       0, "Bandana" },
    { SL_NECK,     15, A_FEED10,     0, "Bell" },
    { SL_NECK,      0, A_CHILD,      0, "Bow tie" },
    { SL_HEAD,     20, A_NONE,       1, "Flowers" },
    { SL_HEAD,     30, A_NONE,       1, "Acorn hat" },
    { SL_HEAD,     15, A_WASH10,     0, "Bow" },
    { SL_HEAD,      0, A_ADULT,      0, "Beret" },
    { SL_HEAD,     45, A_SONGS10,    0, "Headphones" },
    { SL_FACE,     30, A_NONE,       1, "Glasses" },
    { SL_FACE,     40, A_COINS200,   0, "Heart shades" },
    { SL_HELD,     35, A_BUY5,       0, "Satchel" },
    { SL_HELD,     45, A_CATCH20,    0, "Leaf umbrella" },
    { SL_HELD,     50, A_STREAK7,    0, "Star wand" },
    { SL_OUTFIT,   35, A_STREAK3,    0, "Jumper" },
    { SL_OUTFIT,   40, A_CATCH50,    0, "Party dress" },
    { SL_OUTFIT,   45, A_SLEEP10,    0, "Raincoat" },
    { SL_NECK,     20, A_BURROW3,    0, "Leaf collar" },
    { SL_HEAD,     60, A_COINS1000,  0, "Crown" },
    { SL_HEAD,     30, A_FEED50,     0, "Bobble hat" },
    { SL_HEAD,     40, A_LINES20,    0, "Mushroom hat" },
    { SL_FACE,     30, A_SONGS50,    0, "Round shades" },
    { SL_FACE,     45, A_TUMBLE300,  0, "Star shades" },
    { SL_HELD,     20, A_DESIGN3,    0, "Balloon" },
    { SL_HELD,     25, A_OWN12,      0, "Pennant" },
    { SL_HANG,     25, A_HATCH,      0, "Bunting" },
    { SL_HANG,     35, A_CHILD,      0, "Fairy lights" },
    { SL_HANG,     40, A_SLEEP10,    0, "Star mobile" },
    { SL_HANG,     30, A_STREAK3,    0, "Lantern" },
    { SL_HANG,     45, A_SONGS10,    0, "Moon sign" },
    { SL_FLOOR,    15, A_NONE,       0, "Rug" },
    { SL_FLOOR,    25, A_FEED10,     0, "Mushroom stool" },
    { SL_FLOOR,    20, A_WASH10,     0, "Potted plant" },
    { SL_FLOOR,    35, A_PLAY10,     0, "Log bench" },
    { SL_FLOOR,    40, A_BUY5,       0, "Tea table" },
    /* pride flags: free and open from the start (names come from art.c) */
#define FLAG(n) { SL_HELD, 0, A_NONE, 1, n }
    FLAG("Rainbow Pride"), FLAG("Progress Pride"), FLAG("Transgender"), FLAG("Bisexual"),
    FLAG("Lesbian"), FLAG("Pansexual"), FLAG("Non-binary"), FLAG("Asexual"),
    FLAG("Aromantic"), FLAG("Genderfluid"), FLAG("Agender"), FLAG("Intersex"),
    /* island-only wearables: owned only once found on the isle (names in island_items.h) */
#define ISLE_ROW(id, slot, name, r, b, w, hint) { slot, 0, A_ISLE, 0, name },
    ISLE_LIST(ISLE_ROW)
};
_Static_assert(IT_ISLE_0 == ISLE_FIRST, "island items are not where island_items.h says");
_Static_assert(sizeof(items) / sizeof(items[0]) == N_ITEMS, "items table out of step with art.c");

const struct food_def foods[N_FOOD] = {
    { "Berry",         0, A_NONE,    IC_APPLE, 250,   0 },
    { "Acorn cake",    4, A_NONE,    IC_ACORN, 500,  50 },
    { "Honey",         8, A_NONE,    IC_JAR,   300, 200 },
    { "Berry tart",    6, A_FEED10,  IC_APPLE, 400, 100 },
    { "Maple cookie",  5, A_PLAY10,  IC_ACORN, 250, 150 },
    { "Mushroom stew",10, A_WASH10,  IC_MUSH,  700,   0 },
    { "Rainbow cake", 15, A_FEED50,  IC_STAR,  600, 300 },
};

enum { K_STAGE, K_FEEDS, K_WASHES, K_SLEEPS, K_CATCH, K_PLAYS, K_COINS, K_BUYS, K_OWN, K_SONGS, K_STREAK,
       K_BURROW, K_TUMBLE, K_LINES, K_DESIGNS, K_LIKES, K_FINDS };
const struct ach_def achs[N_ACH] = {
    { "Hatched",         "Hatch",      "Hatch your egg",       K_STAGE, ST_BABY },
    { "Growing Up",      "Child",      "Reach child",          K_STAGE, ST_CHILD },
    { "Teen Spirit",     "Teen",       "Reach teen",           K_STAGE, ST_TEEN },
    { "All Grown Up",    "Adult",      "Reach adult",          K_STAGE, ST_ADULT },
    { "Snack Time",      "Feed 10",    "Feed 10 times",        K_FEEDS, 10 },
    { "Foodie",          "Feed 50",    "Feed 50 times",        K_FEEDS, 50 },
    { "Squeaky Clean",   "Wash 10",    "Wash 10 times",        K_WASHES, 10 },
    { "Sleepyhead",      "Sleep 10",   "Sleep 10 times",       K_SLEEPS, 10 },
    { "Acorn Catcher",   "Acorns 20",  "Score 20 in Acorns",   K_CATCH, 20 },
    { "Acorn Master",    "Acorns 50",  "Score 50 in Acorns",   K_CATCH, 50 },
    { "Playmate",        "Play 10",    "Play 10 games",        K_PLAYS, 10 },
    { "Pocket Money",    "Earn 200",  "Earn 200 coins",       K_COINS, 200 },
    { "Tycoon",          "Earn 1000", "Earn 1000 coins",      K_COINS, 1000 },
    { "Shopper",         "Buy 5",      "Buy 5 things",         K_BUYS, 5 },
    { "Wardrobe Pro",    "Own 12",     "Own 12 items",         K_OWN, 12 },
    { "Music Lover",     "Songs 10",   "Play 10 songs",        K_SONGS, 10 },
    { "DJ",              "Songs 50",   "Play 50 songs",        K_SONGS, 50 },
    { "Regular",         "Streak 3",   "3 day streak",         K_STREAK, 3 },
    { "Devoted",         "Streak 7",   "7 day streak",         K_STREAK, 7 },
    { "Burrow Explorer", "Burrow 3",   "Burrow level 3",       K_BURROW, 3 },
    { "Tumble Star",     "Tumble 300", "Score 300 in Tumble",  K_TUMBLE, 300 },
    { "Leaf Cleaner",    "Lines 20",   "Clear 20 leaf lines",  K_LINES, 20 },
    { "Artist",          "Designs 3",  "Save 3 designs",       K_DESIGNS, 3 },
    { "Island Friend",   "Isle 10",    "Like 10 isle places",  K_LIKES, 10 },
    { "Treasure Hunter", "Find 3",     "Find 3 isle items",    K_FINDS, 3 },
};

bool own_has(int i)
{
    if (i < 0 || i >= N_ITEMS)
        return false;
    return (i < 64 ? sv.owned[i >> 3] : sv.owned_hi[(i - 64) >> 3]) & (1 << (i & 7));
}
void own_set(int i)
{
    if (i >= 0 && i < N_ITEMS)
        {
        uint8_t *b = i < 64 ? &sv.owned[i >> 3] : &sv.owned_hi[(i - 64) >> 3];
        *b |= 1 << (i & 7);
    }
}

/* owned wearables and room items (the always-free flags do not count) */
int own_count(void)
{
    int n = 0;
    for (int i = 0; i < IT_FLAG0; i++)
        n += own_has(i);
    return n;
}

bool ach_has(int a) { return a >= 0 && a < N_ACH && (sv.ach & (1u << a)); }
bool item_open(int i) { return own_has(i) || items[i].ach == A_NONE || ach_has(items[i].ach); }
bool food_open(int f) { return foods[f].ach == A_NONE || ach_has(foods[f].ach); }

void wg_add_coins(int n)
{
    if (n <= 0)
        return;
    sv.coins = sv.coins + n > 999 ? 999 : sv.coins + n;
    sv.coins_total += n;
}

int ach_value(int a)
{
    switch (achs[a].kind) {
    case K_STAGE: return pet_stage();
    case K_FEEDS: return sv.feeds;
    case K_WASHES: return sv.washes;
    case K_SLEEPS: return sv.sleeps;
    case K_CATCH: return sv.best_score > 9999 ? 9999 : (int)sv.best_score;
    case K_PLAYS: return sv.plays;
    case K_COINS: return sv.coins_total > 9999 ? 9999 : (int)sv.coins_total;
    case K_BUYS: return sv.buys;
    case K_OWN: return own_count();
    case K_SONGS: return sv.songs;
    case K_STREAK: return sv.best_streak;
    case K_BURROW: return sv.burrow;
    case K_TUMBLE: return sv.tumble;
    case K_LINES: return sv.lines;
    case K_DESIGNS: return sv.designs;
    case K_LIKES: return sv.likes > 999 ? 999 : sv.likes;
    case K_FINDS: return sv.finds;
    }
    return 0;
}

int ach_earned(void)
{
    int n = 0;
    for (int a = 0; a < N_ACH; a++)
        n += ach_has(a);
    return n;
}

int ach_unlocks(int a)
{
    int n = 0;
    for (int i = 0; i < N_ITEMS; i++)
        n += items[i].ach == a && items[i].price > 0;
    for (int f = 0; f < N_FOOD; f++)
        n += foods[f].ach == a;
    return n;
}

/* the badge is earned: price-0 items it unlocks are given at once */
static void ach_award(int a)
{
    sv.ach |= 1u << a;
    if (a == A_ADULT)
        pet_add_egg(rb->rand() % NSPECIES);        /* raising a pet to adult brings a new egg */
    for (int i = 0; i < N_ITEMS; i++)
        if (items[i].ach == a && items[i].price == 0)
            own_set(i);
}

static void grant_free(void)
{
    for (int i = 0; i < N_ITEMS; i++)
        if (items[i].ach == A_NONE && items[i].price == 0)
            own_set(i);
}

int ach_poll(void)
{
    if (!sv.created)
        return -1;
    for (int a = 0; a < N_ACH; a++)
        if (!ach_has(a) && ach_value(a) >= (int)achs[a].goal) {
            ach_award(a);
            return a;
        }
    return -1;
}

void pet_count_designs(void)
{
    unsigned m = gfx_designs_present(), n = 0;
    for (; m; m >>= 1)
        n += m & 1;
    if (n > sv.designs)
        sv.designs = n;
}

void ach_sync(void)
{
    pet_count_designs();
    grant_free();
    for (int a = 0; a < N_ACH; a++)
        if (!ach_has(a) && ach_value(a) >= (int)achs[a].goal)
            ach_award(a);
}

/* what an arcade game reported in result.txt (unknown or missing keys are 0 / NULL) */
void note_arcade(const char *game, int level, int score, int lines, int designs)
{
    if (sv.plays < 65535)
        sv.plays++;
    if (game && !rb->strcmp(game, "burrow") && level > sv.burrow)
        sv.burrow = level > 99 ? 99 : level;
    if (game && !rb->strcmp(game, "tumble") && score > sv.tumble)
        sv.tumble = score > 9999 ? 9999 : score;
    if (lines > 0)
        sv.lines = sv.lines + lines > 9999 ? 9999 : sv.lines + lines;
    if (designs > sv.designs)
        sv.designs = designs > N_DESIGNS ? N_DESIGNS : designs;
}

/* a new calendar day in a row extends the streak (the RTC runs as local time) */
static void streak_update(uint32_t wall)
{
    if (!sv.created || !wall)
        return;
    uint32_t day = wall / 86400;
    if (day == sv.last_day || day < sv.last_day)
        return;
    sv.streak = (sv.last_day && day == sv.last_day + 1 && sv.streak < 255) ? sv.streak + 1 : 1;
    if (sv.streak > sv.best_streak)
        sv.best_streak = sv.streak;
    sv.last_day = day;
}

uint32_t rtc_now(void)
{
    struct tm *t = rb->get_time();
    if (t->tm_year + 1900 < 2025)
        return 0;
    return (uint32_t)rb->mktime(t);
}

static uint16_t crc_of(const struct wg_save *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < sizeof(*s) - 4; i++) { /* all but crc + pad3 */
        a = (a + p[i]) % 251;
        b = (b + a) % 251;
    }
    return (uint16_t)((b << 8) | a);
}

static void pet_store_active(void)
{
    struct pet_slot *p = &sv.pets[sv.active < ISLE_MAX_PETS ? sv.active : 0];
    rb->strlcpy(p->name, sv.name, sizeof(p->name));
    p->used = 1;
    p->sleeping = sv.sleeping;
    p->look = sv.look;
    for (int k = 0; k < N_COUNT; k++)
        p->need[k] = sv.need[k];
    p->age_min = sv.age_min;
}

void pet_switch(int n)
{
    if (n < 0 || n >= ISLE_MAX_PETS || !sv.pets[n].used || n == sv.active)
        return;
    pet_store_active();
    const struct pet_slot *p = &sv.pets[n];
    rb->strlcpy(sv.name, p->name, sizeof(sv.name));
    sv.sleeping = p->sleeping;
    sv.look = p->look;
    for (int k = 0; k < N_COUNT; k++)
        sv.need[k] = p->need[k];
    sv.age_min = p->age_min;
    sv.active = n;
}

/* a new egg in a free slot; its animal is the given species */
int pet_add_egg(int species)
{
    pet_store_active();
    for (int i = 0; i < ISLE_MAX_PETS; i++) {
        struct pet_slot *p = &sv.pets[i];
        if (p->used)
            continue;
        rb->memset(p, 0, sizeof(*p));
        p->used = 1;
        rb->strlcpy(p->name, wg_default_name(species), sizeof(p->name));
        p->look.species = species;
        p->look.variant = rb->rand() % N_PALETTES;
        p->look.eye = rb->rand() % N_EYES;
        p->look.style = rb->rand() & 1;
        for (int k = 0; k < N_COUNT; k++)
            p->need[k] = 800;
        sv.n_pets++;
        return i;
    }
    return -1;
}

void pet_save(void)
{
    uint32_t t = rtc_now();
    if (!sv.created)
        return;
    pet_store_active();
    if (t)
        sv.last_time = t;
    sv.magic = SAVE_MAGIC;
    sv.version = SAVE_VERSION;
    sv.size = sizeof(sv);
    sv.crc = 0;
    sv.crc = crc_of(&sv);
    rb->mkdir("/.rockbox");
    rb->mkdir(SAVE_DIR);
    int fd = rb->open(SAVE_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0)
        return;
    rb->write(fd, &sv, sizeof(sv));
    rb->close(fd);
}

/* version 1 file: one outfit + one accessory, 4 colours, 3 species */
struct wg_save_v1 {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time, age_min, best_score;
    uint16_t need[N_COUNT];
    uint16_t coins;
    uint8_t  species, variant, outfit, acc;
    uint8_t  owned_outfit, owned_acc;
    uint8_t  food[3];
    uint8_t  created, sleeping, school_on, school_from, school_to, pad;
    char     name[NAME_LEN + 1];
    uint8_t  pad2[3];
    uint16_t crc;
    uint16_t pad3;
};

static uint16_t crc_bytes(const void *d, size_t n)
{
    const uint8_t *p = d;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; i++) {
        a = (a + p[i]) % 251;
        b = (b + a) % 251;
    }
    return (uint16_t)((b << 8) | a);
}

/* v1 outfit 1..3 = scarf, tunic, overalls; acc 1..3 = flower, glasses, acorn hat */
static void migrate_v1(const struct wg_save_v1 *o)
{
    static const uint8_t outfit_item[4] = { 0xff, IT_SCARF, IT_TUNIC, IT_OVERALLS };
    static const uint8_t acc_item[4] = { 0xff, IT_FLOWERS, IT_GLASSES, IT_ACORNHAT };
    rb->memset(&sv, 0, sizeof(sv));
    sv.last_time = o->last_time;
    sv.age_min = o->age_min;
    sv.best_score = o->best_score;
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = o->need[i];
    sv.coins = o->coins;
    sv.look.species = o->species < NSPECIES ? o->species : 0;
    sv.look.variant = o->variant & 3;
    sv.look.eye = o->variant % N_EYES;
    for (int k = 1; k < 4; k++) {
        if (o->owned_outfit & (1 << k))
            own_set(outfit_item[k]);
        if (o->owned_acc & (1 << k))
            own_set(acc_item[k]);
    }
    if (o->outfit && o->outfit < 4) {
        int it = outfit_item[o->outfit];
        sv.look.worn[items[it].slot] = it + 1;
        own_set(it);
    }
    if (o->acc && o->acc < 4) {
        int it = acc_item[o->acc];
        sv.look.worn[items[it].slot] = it + 1;
        own_set(it);
    }
    for (int i = 0; i < 3; i++)
        sv.food[i] = o->food[i];
    sv.created = o->created;
    sv.sleeping = o->sleeping;
    sv.school_on = o->school_on;
    sv.school_from = o->school_from;
    sv.school_to = o->school_to;
    rb->strlcpy(sv.name, o->name, sizeof(sv.name));
}

/* version 2 file: a look without the custom design; version 3 adds it. Both have 3 foods,
 * five wearable slots and a 16-bit owned map (the same item numbers as now). */
struct look_v3 {
    uint8_t species, variant, eye, mark, style;
    uint8_t worn[5];
    uint8_t design;                           /* not in v2 files */
};
struct wg_save_v3 {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time, age_min, best_score;
    uint16_t need[N_COUNT];
    uint16_t coins, owned;
    struct look_v3 look;
    uint8_t  food[3];
    uint8_t  created, sleeping, school_on, school_from, school_to;
    char     name[NAME_LEN + 1];
    uint8_t  pad[2];
    uint16_t crc;
    uint16_t pad3;
};
struct look_v2 {
    uint8_t species, variant, eye, mark, style;
    uint8_t worn[5];
};
struct wg_save_v2 {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time, age_min, best_score;
    uint16_t need[N_COUNT];
    uint16_t coins, owned;
    struct look_v2 look;
    uint8_t  food[3];
    uint8_t  created, sleeping, school_on, school_from, school_to;
    char     name[NAME_LEN + 1];
    uint8_t  pad[2];
    uint16_t crc;
    uint16_t pad3;
};

#define V4_SIZE 108                               /* bytes of a v4 save file */
#define V4_COPY (offsetof(struct wg_save, designs) + 1)   /* v4 fields that v5 keeps in place */

static void migrate_v3(const struct wg_save_v3 *o)
{
    rb->memset(&sv, 0, sizeof(sv));
    sv.last_time = o->last_time;
    sv.age_min = o->age_min;
    sv.best_score = o->best_score;
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = o->need[i];
    sv.coins = o->coins;
    sv.owned[0] = o->owned & 0xff;
    sv.owned[1] = o->owned >> 8;
    sv.look.species = o->look.species;
    sv.look.variant = o->look.variant;
    sv.look.eye = o->look.eye;
    sv.look.mark = o->look.mark;
    sv.look.style = o->look.style;
    for (int i = 0; i < 5; i++)
        sv.look.worn[i] = o->look.worn[i];
    sv.look.design = o->look.design;
    for (int i = 0; i < 3; i++)
        sv.food[i] = o->food[i];
    sv.created = o->created;
    sv.sleeping = o->sleeping;
    sv.school_on = o->school_on;
    sv.school_from = o->school_from;
    sv.school_to = o->school_to;
    rb->strlcpy(sv.name, o->name, sizeof(sv.name));
}

static void migrate_v2(const struct wg_save_v2 *o)
{
    struct wg_save_v3 t;
    rb->memset(&t, 0, sizeof(t));
    t.last_time = o->last_time;
    t.age_min = o->age_min;
    t.best_score = o->best_score;
    for (int i = 0; i < N_COUNT; i++)
        t.need[i] = o->need[i];
    t.coins = o->coins;
    t.owned = o->owned;
    rb->memcpy(&t.look, &o->look, sizeof(o->look));
    for (int i = 0; i < 3; i++)
        t.food[i] = o->food[i];
    t.created = o->created;
    t.sleeping = o->sleeping;
    t.school_on = o->school_on;
    t.school_from = o->school_from;
    t.school_to = o->school_to;
    rb->strlcpy(t.name, o->name, sizeof(t.name));
    migrate_v3(&t);
}

/* after loading an older file: free items, and the badges its state already earns (no toasts) */
static void migrated(void)
{
    sv.n_pets = 1;
    sv.active = 0;
    for (int s = 0; s < N_WEAR_SLOTS; s++)
        if (sv.look.worn[s])
            own_set(sv.look.worn[s] - 1);
    sv.coins_total = sv.coins;
    ach_sync();
}

bool pet_load(void)
{
    static union { struct wg_save v5; struct wg_save_v3 v3; struct wg_save_v2 v2; struct wg_save_v1 v1; } u;
    int fd = rb->open(SAVE_PATH, O_RDONLY);
    if (fd < 0)
        return false;
    ssize_t n = rb->read(fd, &u, sizeof(u));
    rb->close(fd);
    if (n < 12 || u.v5.magic != SAVE_MAGIC)
        return false;
    if (u.v5.version == 1 && n == (ssize_t)sizeof(u.v1) && u.v1.size == sizeof(u.v1)) {
        uint16_t c = u.v1.crc;
        u.v1.crc = 0;
        if (crc_bytes(&u.v1, sizeof(u.v1) - 4) != c)
            return false;
        migrate_v1(&u.v1);
        migrated();
        return sv.created != 0;
    }
    if (u.v5.version == 2 && n == (ssize_t)sizeof(u.v2) && u.v2.size == sizeof(u.v2)) {
        uint16_t c = u.v2.crc;
        u.v2.crc = 0;
        if (crc_bytes(&u.v2, sizeof(u.v2) - 4) != c)
            return false;
        migrate_v2(&u.v2);
        migrated();
        return sv.created != 0;
    }
    if (u.v5.version == 3 && n == (ssize_t)sizeof(u.v3) && u.v3.size == sizeof(u.v3)) {
        uint16_t c = u.v3.crc;
        u.v3.crc = 0;
        if (crc_bytes(&u.v3, sizeof(u.v3) - 4) != c)
            return false;
        migrate_v3(&u.v3);
        migrated();
        return sv.created != 0;
    }
    if (u.v5.version == 4 && n == V4_SIZE) {          /* v4: the v5 fields are all new, the front is the same */
        uint16_t c = *(uint16_t *)((uint8_t *)&u + V4_SIZE - 4);
        *(uint16_t *)((uint8_t *)&u + V4_SIZE - 4) = 0;
        if (crc_bytes(&u, V4_SIZE - 4) != c)
            return false;
        rb->memcpy(&sv, &u, V4_COPY);
        rb->memset((uint8_t *)&sv + V4_COPY, 0, sizeof(sv) - V4_COPY);
        sv.version = SAVE_VERSION;
        sv.n_pets = 1;
        grant_free();
        return sv.created != 0 && sv.look.species < NSPECIES;
    }
    if (u.v5.version != SAVE_VERSION || n != (ssize_t)sizeof(u.v5) || u.v5.size != sizeof(u.v5))
        return false;
    uint16_t c = u.v5.crc;
    u.v5.crc = 0;
    if (crc_of(&u.v5) != c)
        return false;
    u.v5.crc = c;
    sv = u.v5;
    if (sv.look.species >= NSPECIES || sv.look.variant >= N_PALETTES || sv.look.eye >= N_EYES
        || sv.look.design > N_DESIGNS)
        return false;
    for (int s = 0; s < N_SLOTS; s++)
        if (sv.look.worn[s] > N_ITEMS)
            sv.look.worn[s] = 0;
    if (sv.active >= ISLE_MAX_PETS || sv.n_pets < 1 || sv.n_pets > ISLE_MAX_PETS)
        return false;
    grant_free();
    return sv.created != 0;
}

void pet_new(const struct look *l, const char *name)
{
    rb->memset(&sv, 0, sizeof(sv));
    sv.look = *l;
    for (int s = 0; s < N_SLOTS; s++)
        if (l->worn[s])
            own_set(l->worn[s] - 1);
    grant_free();
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = 800;
    sv.coins = 10;
    sv.school_from = 8;
    sv.school_to = 15;
    rb->strlcpy(sv.name, name, sizeof(sv.name));
    sv.created = 1;
    sv.n_pets = 1;
    sv.last_time = rtc_now();
    streak_update(sv.last_time);
}

/* next value of worn[slot] among "none" and the items allowed (default: the ones owned) */
int slot_cycle(const struct look *l, int slot, int dir, const uint8_t *only_mask)
{
    int cur = l->worn[slot];                      /* 0 or item + 1 */
    for (int step = 0; step <= N_ITEMS; step++) {
        cur = (cur + dir + N_ITEMS + 1) % (N_ITEMS + 1);
        if (cur == 0)
            return 0;
        int i = cur - 1;
        if (items[i].slot != slot)
            continue;
        if (only_mask ? (only_mask[i >> 3] & (1 << (i & 7))) : own_has(i))
            return cur;
    }
    return 0;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void pet_add(int need, int amount)
{
    sv.need[need] = clampi((int)sv.need[need] + amount, 0, NEED_MAX);
}

/* school time test on a wall-clock second count (the RTC runs as local time) */
static bool school_at(uint32_t t)
{
    if (!sv.school_on || !t)
        return false;
    uint32_t days = t / 86400;
    int wday = (days + 4) % 7;                   /* 1 Jan 1970 was a Thursday; 0 = Sunday */
    int mod = (t % 86400) / 60;
    if (wday == 0 || wday == 6)
        return false;
    int a = sv.school_from * 60, b = sv.school_to * 60;
    return a < b ? (mod >= a && mod < b) : (mod >= a || mod < b);
}

bool pet_school_now(void) { return school_at(rtc_now()); }

/* one minute of life */
static void step_minute(uint32_t wall)
{
    if (school_at(wall))
        return;                                   /* needs and age wait */
    sv.age_min++;
    for (int i = 0; i < ISLE_MAX_PETS; i++) {          /* the other pets: life at half speed */
        struct pet_slot *p = &sv.pets[i];
        if (i == sv.active || !p->used)
            continue;
        p->age_min++;
        if (!(p->age_min & 1)) {
            for (int k = 0; k < N_COUNT; k++)
                p->need[k] = p->need[k] > 1 ? p->need[k] - 1 : 0;
        }
    }
    if (sv.sleeping) {
        pet_add(N_ENERGY, 6);
        pet_add(N_HUNGER, -1);
        if (sv.need[N_ENERGY] >= 960)
            sv.sleeping = 0;
        return;
    }
    pet_add(N_HUNGER, -1);
    if (sv.age_min & 1)
        pet_add(N_HAPPY, -1);
    pet_add(N_ENERGY, -1);
    pet_add(N_CLEAN, -1);
    if (sv.need[N_HUNGER] < 200 || sv.need[N_CLEAN] < 200)
        pet_add(N_HAPPY, -1);                     /* neglect makes it sulk, nothing worse */
}

void pet_catch_up(void)
{
    uint32_t now = rtc_now();
    if (!sv.created || !now || !sv.last_time || now <= sv.last_time) {
        sv.last_time = now;                       /* clock invalid or went back: resume */
        streak_update(now);
        return;
    }
    uint32_t mins = (now - sv.last_time) / 60;
    if (mins > MAX_OFFLINE_MIN)
        mins = MAX_OFFLINE_MIN;
    uint32_t loop = mins > CATCHUP_CAP_MIN ? CATCHUP_CAP_MIN : mins;
    sv.age_min += mins - loop;                    /* only needs are capped, life goes on */
    for (uint32_t i = 0; i < loop; i++)
        step_minute(now - (loop - i) * 60);
    sv.last_time = now;
    streak_update(now);
}

/* in-session: one step per 60 s of ticks */
void pet_tick_session(void)
{
    static long next;
    long t = *rb->current_tick;
    if (!next)
        next = t + 60 * HZ;
    while (TIME_AFTER(t, next)) {
        next += 60 * HZ;
        step_minute(rtc_now());
        streak_update(rtc_now());
    }
}

int pet_stage_of(uint32_t age_min)
{
    int s = ST_EGG;
    for (int i = 0; i < 4; i++)
        if (age_min >= stage_at[i])
            s = ST_BABY + i;
    return s;
}

int pet_stage(void) { return pet_stage_of(sv.age_min); }

int pet_mood(void)
{
    if (sv.sleeping)
        return FACE_SLEEP;
    int low = 0, mn = NEED_MAX;
    for (int i = 0; i < N_COUNT; i++) {
        if (sv.need[i] < 300)
            low++;
        if (sv.need[i] < mn)
            mn = sv.need[i];
    }
    if (mn < 150 || low >= 2)
        return FACE_SULK;
    if (low == 1)
        return FACE_SAD;
    return FACE_NEUTRAL;
}
