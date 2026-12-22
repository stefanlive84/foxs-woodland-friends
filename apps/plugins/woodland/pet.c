/* Pet state, time simulation and save file. */
#include "woodland.h"

struct wg_save sv;

#define CATCHUP_CAP_MIN  (10 * 60)     /* needs decay for at most 10 hours of power-off */
#define MAX_OFFLINE_MIN  (30 * 24 * 60)

/* minutes of life at which each stage starts: baby, child, teen, adult */
static const uint32_t stage_at[] = { 5, 12 * 60, 2 * 24 * 60, 5 * 24 * 60 };

const struct item_def items[N_ITEMS] = {
    /* slot      price unlock   starter */
    { SL_OUTFIT, 30, 0,        1, "Tunic" },
    { SL_OUTFIT, 40, 0,        1, "Overalls" },
    { SL_NECK,   20, 0,        1, "Scarf" },
    { SL_NECK,   25, ST_TEEN,  0, "Bandana" },
    { SL_NECK,   15, 0,        0, "Bell" },
    { SL_NECK,   20, ST_CHILD, 0, "Bow tie" },
    { SL_HEAD,   20, 0,        1, "Flowers" },
    { SL_HEAD,   30, 0,        1, "Acorn hat" },
    { SL_HEAD,   15, 0,        0, "Bow" },
    { SL_HEAD,   35, ST_ADULT, 0, "Beret" },
    { SL_HEAD,   45, 0,        0, "Headphones" },
    { SL_FACE,   30, 0,        1, "Glasses" },
    { SL_FACE,   40, 0,        0, "Heart shades" },
    { SL_HELD,   35, 0,        0, "Satchel" },
    { SL_HELD,   45, 0,        0, "Leaf umbrella" },
    { SL_HELD,   50, 0,        0, "Star wand" },
};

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

void pet_save(void)
{
    uint32_t t = rtc_now();
    if (!sv.created)
        return;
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
    uint8_t  food[N_FOOD];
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
            sv.owned |= 1 << outfit_item[k];
        if (o->owned_acc & (1 << k))
            sv.owned |= 1 << acc_item[k];
    }
    if (o->outfit && o->outfit < 4) {
        int it = outfit_item[o->outfit];
        sv.look.worn[items[it].slot] = it + 1;
        sv.owned |= 1 << it;
    }
    if (o->acc && o->acc < 4) {
        int it = acc_item[o->acc];
        sv.look.worn[items[it].slot] = it + 1;
        sv.owned |= 1 << it;
    }
    for (int i = 0; i < N_FOOD; i++)
        sv.food[i] = o->food[i];
    sv.created = o->created;
    sv.sleeping = o->sleeping;
    sv.school_on = o->school_on;
    sv.school_from = o->school_from;
    sv.school_to = o->school_to;
    rb->strlcpy(sv.name, o->name, sizeof(sv.name));
}

/* version 2 file: same as now but a look without the custom design */
struct look_v2 {
    uint8_t species, variant, eye, mark, style;
    uint8_t worn[N_SLOTS];
};
struct wg_save_v2 {
    uint32_t magic;
    uint16_t version, size;
    uint32_t last_time, age_min, best_score;
    uint16_t need[N_COUNT];
    uint16_t coins, owned;
    struct look_v2 look;
    uint8_t  food[N_FOOD];
    uint8_t  created, sleeping, school_on, school_from, school_to;
    char     name[NAME_LEN + 1];
    uint8_t  pad[2];
    uint16_t crc;
    uint16_t pad3;
};

static void migrate_v2(const struct wg_save_v2 *o)
{
    rb->memset(&sv, 0, sizeof(sv));
    sv.last_time = o->last_time;
    sv.age_min = o->age_min;
    sv.best_score = o->best_score;
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = o->need[i];
    sv.coins = o->coins;
    sv.owned = o->owned;
    sv.look.species = o->look.species;
    sv.look.variant = o->look.variant;
    sv.look.eye = o->look.eye;
    sv.look.mark = o->look.mark;
    sv.look.style = o->look.style;
    for (int i = 0; i < N_SLOTS; i++)
        sv.look.worn[i] = o->look.worn[i];
    for (int i = 0; i < N_FOOD; i++)
        sv.food[i] = o->food[i];
    sv.created = o->created;
    sv.sleeping = o->sleeping;
    sv.school_on = o->school_on;
    sv.school_from = o->school_from;
    sv.school_to = o->school_to;
    rb->strlcpy(sv.name, o->name, sizeof(sv.name));
}

bool pet_load(void)
{
    static union { struct wg_save v3; struct wg_save_v2 v2; struct wg_save_v1 v1; } u;
    int fd = rb->open(SAVE_PATH, O_RDONLY);
    if (fd < 0)
        return false;
    ssize_t n = rb->read(fd, &u, sizeof(u));
    rb->close(fd);
    if (n < 12 || u.v3.magic != SAVE_MAGIC)
        return false;
    if (u.v3.version == 1 && n == (ssize_t)sizeof(u.v1) && u.v1.size == sizeof(u.v1)) {
        uint16_t c = u.v1.crc;
        u.v1.crc = 0;
        if (crc_bytes(&u.v1, sizeof(u.v1) - 4) != c)
            return false;
        migrate_v1(&u.v1);
        return sv.created != 0;
    }
    if (u.v3.version == 2 && n == (ssize_t)sizeof(u.v2) && u.v2.size == sizeof(u.v2)) {
        uint16_t c = u.v2.crc;
        u.v2.crc = 0;
        if (crc_bytes(&u.v2, sizeof(u.v2) - 4) != c)
            return false;
        migrate_v2(&u.v2);
        return sv.created != 0;
    }
    if (u.v3.version != SAVE_VERSION || n != (ssize_t)sizeof(u.v3) || u.v3.size != sizeof(u.v3))
        return false;
    uint16_t c = u.v3.crc;
    u.v3.crc = 0;
    if (crc_of(&u.v3) != c)
        return false;
    u.v3.crc = c;
    sv = u.v3;
    if (sv.look.species >= NSPECIES || sv.look.variant >= N_PALETTES || sv.look.eye >= N_EYES
        || sv.look.design > N_DESIGNS)
        return false;
    return sv.created != 0;
}

void pet_new(const struct look *l, const char *name)
{
    rb->memset(&sv, 0, sizeof(sv));
    sv.look = *l;
    for (int s = 0; s < N_SLOTS; s++)
        if (l->worn[s])
            sv.owned |= 1 << (l->worn[s] - 1);
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = 800;
    sv.coins = 10;
    sv.school_from = 8;
    sv.school_to = 15;
    rb->strlcpy(sv.name, name, sizeof(sv.name));
    sv.created = 1;
    sv.last_time = rtc_now();
}

/* next value of worn[slot] among "none" and the items in owned_mask */
int slot_cycle(const struct look *l, int slot, int dir, unsigned owned_mask)
{
    int cur = l->worn[slot];                      /* 0 or item + 1 */
    for (int step = 0; step <= N_ITEMS; step++) {
        cur = (cur + dir + N_ITEMS + 1) % (N_ITEMS + 1);
        if (cur == 0)
            return 0;
        if (items[cur - 1].slot == slot && (owned_mask & (1u << (cur - 1))))
            return cur;
    }
    return 0;
}

/* gives the pet any wearable its life stage unlocks; returns the first new one */
int pet_unlocked(void)
{
    int st = pet_stage(), got = -1;
    for (int i = 0; i < N_ITEMS; i++)
        if (items[i].unlock && st >= items[i].unlock && !(sv.owned & (1 << i))) {
            sv.owned |= 1 << i;
            if (got < 0)
                got = i;
        }
    return got;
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
    }
}

int pet_stage(void)
{
    int s = ST_EGG;
    for (int i = 0; i < 4; i++)
        if (sv.age_min >= stage_at[i])
            s = ST_BABY + i;
    return s;
}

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
