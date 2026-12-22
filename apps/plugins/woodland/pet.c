/* Pet state, time simulation and save file. */
#include "woodland.h"

struct wg_save sv;

#define CATCHUP_CAP_MIN  (10 * 60)     /* needs decay for at most 10 hours of power-off */
#define MAX_OFFLINE_MIN  (30 * 24 * 60)

/* minutes of life at which each stage starts: baby, child, teen, adult */
static const uint32_t stage_at[] = { 5, 12 * 60, 2 * 24 * 60, 5 * 24 * 60 };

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

bool pet_load(void)
{
    static struct wg_save tmp;
    int fd = rb->open(SAVE_PATH, O_RDONLY);
    if (fd < 0)
        return false;
    ssize_t n = rb->read(fd, &tmp, sizeof(tmp));
    rb->close(fd);
    if (n != (ssize_t)sizeof(tmp) || tmp.magic != SAVE_MAGIC || tmp.version != SAVE_VERSION
        || tmp.size != sizeof(tmp))
        return false;
    uint16_t c = tmp.crc;
    tmp.crc = 0;
    if (crc_of(&tmp) != c)
        return false;
    tmp.crc = c;
    sv = tmp;
    return sv.created != 0;
}

void pet_new(int species, int variant, int outfit, int acc, const char *name)
{
    rb->memset(&sv, 0, sizeof(sv));
    sv.species = species;
    sv.variant = variant;
    sv.outfit = outfit;
    sv.acc = acc;
    sv.owned_outfit = 1 | (1 << outfit);
    sv.owned_acc = 1 | (1 << acc);
    for (int i = 0; i < N_COUNT; i++)
        sv.need[i] = 800;
    sv.food[FOOD_BERRY] = 0;
    sv.coins = 10;
    sv.school_on = 0;
    sv.school_from = 8;
    sv.school_to = 15;
    rb->strlcpy(sv.name, name, sizeof(sv.name));
    sv.created = 1;
    sv.last_time = rtc_now();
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
