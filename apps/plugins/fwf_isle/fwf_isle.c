/* Woodland Isle: a new island every trip. The pet walks a 48x48 tile map (generated
 * from a random seed: meadow, pond and stream, forest, hills, beach, a cave area),
 * digs shiny spots for coins, island-only wearables and (rarely) an egg, and goes
 * home when it gets sleepy. Result keys go to result.txt for the pet game.
 * Original game, GPL-2.0-or-later like the rest of the tree. */
#include "fwf.h"
#include "../woodland/island_items.h"
#ifdef ISLE_TEST
#include <stdlib.h>
#endif

#define GAME   "isle"

static inline int iabs(int v) { return v < 0 ? -v : v; }
static int iatoi(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return v;
}
static bool starts(const char *p, const char *key)
{
    while (*key)
        if (*p++ != *key++)
            return false;
    return true;
}
#define MW     48
#define MH     48
#define TS     8
#define VOY    14                   /* the map view starts below the status strip */
#define VW     LCD_WIDTH
#define VH     (LCD_HEIGHT - VOY)
#define MAX_SPOTS 10
#define NSPECIES 10

enum { T_MEADOW, T_WATER, T_FOREST, T_HILLS, T_BEACH, T_CAVE, T_SEA };
static const char *const ter_name[7] = { "Meadow", "Water", "Forest", "Hills", "Beach", "Cave", "Sea" };

/* the whole island: terrain in bits 0-2, bit 3 = a blocker that was cleared to keep it reachable */
static uint8_t map[MW * MH];
static uint8_t seen[MW * MH];
static uint16_t queue[MW * MH];
static uint32_t rng;
static int start_x, start_y;

struct spot { uint8_t x, y, dug; };
static struct spot spots[MAX_SPOTS];
static int nspots;

static uint32_t rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static uint32_t hash2(int x, int y, uint32_t salt)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* smooth value noise, 0..255, lattice spacing "cell" tiles */
static int vnoise(int x, int y, int cell, uint32_t salt)
{
    int gx = x / cell, gy = y / cell;
    int fx = (x % cell) * 256 / cell, fy = (y % cell) * 256 / cell;
    fx = (fx * fx * (768 - 2 * fx)) >> 16;
    fy = (fy * fy * (768 - 2 * fy)) >> 16;
    int a = hash2(gx, gy, salt) & 255, b = hash2(gx + 1, gy, salt) & 255;
    int c = hash2(gx, gy + 1, salt) & 255, d = hash2(gx + 1, gy + 1, salt) & 255;
    int t = a + (((b - a) * fx) >> 8), u = c + (((d - c) * fx) >> 8);
    return t + (((u - t) * fy) >> 8);
}

#define TER(x, y) (map[(y) * MW + (x)] & 7)

static bool blocked(int x, int y)
{
    if (x < 0 || y < 0 || x >= MW || y >= MH)
        return true;
    uint8_t v = map[y * MW + x];
    if (v & 8)
        return false;
    switch (v & 7) {
    case T_SEA: return true;
    case T_FOREST: return hash2(x, y, 7) % 100 < 34;     /* trees */
    case T_HILLS: return hash2(x, y, 7) % 100 < 10;      /* boulders */
    case T_CAVE: return hash2(x, y, 7) % 100 < 14;
    }
    return false;
}

static bool is_land(int x, int y) { return TER(x, y) != T_SEA; }

/* paint a blob of one terrain around a random inner land tile */
static void stamp(int t, int r)
{
    for (int tries = 0; tries < 200; tries++) {
        int cx = rnd() % MW, cy = rnd() % MH, dx = cx - 24, dy = cy - 24;
        if (dx * dx + dy * dy > 12 * 12 || TER(cx, cy) == T_SEA)
            continue;
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++)
                if (x > 0 && y > 0 && x < MW - 1 && y < MH - 1 && is_land(x, y) && TER(x, y) != T_BEACH
                    && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + 1)
                    map[y * MW + x] = t;
        return;
    }
}

static void count_terrain(int *cnt)
{
    for (int i = 0; i < 7; i++)
        cnt[i] = 0;
    for (int i = 0; i < MW * MH; i++)
        cnt[map[i] & 7]++;
}

static int flood(void)
{
    int head = 0, tail = 0;
    for (int i = 0; i < MW * MH; i++)
        seen[i] = 0;
    queue[tail++] = start_y * MW + start_x;
    seen[start_y * MW + start_x] = 1;
    while (head < tail) {
        int p = queue[head++], x = p % MW, y = p / MW;
        static const signed char dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx < 0 || ny < 0 || nx >= MW || ny >= MH || seen[ny * MW + nx] || blocked(nx, ny))
                continue;
            seen[ny * MW + nx] = 1;
            queue[tail++] = ny * MW + nx;
        }
    }
    return tail;
}

/* open a path to every walkable pocket by clearing the trees or rocks that wall it in */
static void connect(void)
{
    static const signed char dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
    for (int iter = 0; iter < 40; iter++) {
        int cleared = 0;
        flood();
        for (int y = 1; y < MH - 1; y++)
            for (int x = 1; x < MW - 1; x++) {
                if (!is_land(x, y) || !blocked(x, y))
                    continue;
                bool near_seen = false, near_pocket = false;
                for (int d = 0; d < 4; d++) {
                    int nx = x + dx[d], ny = y + dy[d];
                    if (seen[ny * MW + nx]) near_seen = true;
                    else if (is_land(nx, ny) && !blocked(nx, ny)) near_pocket = true;
                }
                if (near_seen && near_pocket) {
                    map[y * MW + x] |= 8;
                    cleared++;
                }
            }
        if (!cleared)
            break;
    }
    flood();
}

static void gen(uint32_t seed)
{
    uint32_t s1 = seed * 3 + 1, s2 = seed * 5 + 7, s3 = seed * 7 + 3;
    int cnt[7];
    rng = seed | 1;
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int dx = x - 24, dy = y - 24, d2 = dx * dx + dy * dy;
            int R = 17 + vnoise(x, y, 7, s3) * 6 / 255, t;
            if (d2 >= R * R) {
                t = T_SEA;
            } else if (d2 >= (R - 3) * (R - 3)) {
                t = T_BEACH;
            } else {
                int e = vnoise(x, y, 11, s1), m = vnoise(x, y, 8, s2);
                t = e > 180 ? T_HILLS : m > 150 ? T_FOREST : e < 55 ? T_WATER : T_MEADOW;
            }
            map[y * MW + x] = t;
        }
    /* every biome must exist: top up whatever the noise left short */
    count_terrain(cnt);
    if (cnt[T_MEADOW] < 60) stamp(T_MEADOW, 5);
    if (cnt[T_WATER] < 30) stamp(T_WATER, 4);
    if (cnt[T_FOREST] < 60) stamp(T_FOREST, 5);
    if (cnt[T_HILLS] < 50) stamp(T_HILLS, 5);
    /* the cave area: a patch of cave floor on the hills if there are any */
    {
        int cx = -1, cy = -1;
        for (int tries = 0; tries < 300 && cx < 0; tries++) {
            int x = rnd() % MW, y = rnd() % MH;
            if (TER(x, y) == T_HILLS && (x - 24) * (x - 24) + (y - 24) * (y - 24) < 14 * 14) { cx = x; cy = y; }
        }
        if (cx < 0) {
            stamp(T_CAVE, 3);
        } else {
            for (int y = cy - 3; y <= cy + 3; y++)
                for (int x = cx - 3; x <= cx + 3; x++)
                    if (x > 0 && y > 0 && x < MW - 1 && y < MH - 1 && is_land(x, y) && TER(x, y) != T_BEACH
                        && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= 10)
                        map[y * MW + x] = T_CAVE;
        }
    }
    /* a stream from a pond down to the sea (shallow: the pet can paddle across) */
    {
        int x = -1, y = -1;
        for (int tries = 0; tries < 600 && x < 0; tries++) {
            int a = rnd() % MW, b = rnd() % MH;
            if (TER(a, b) == T_WATER) { x = a; y = b; }
        }
        if (x >= 0) {
            int sx = x >= 24 ? 1 : -1, sy = y >= 24 ? 1 : -1;
            for (int step = 0; step < 60 && x > 0 && y > 0 && x < MW - 1 && y < MH - 1 && TER(x, y) != T_SEA; step++) {
                if (TER(x, y) != T_CAVE)
                    map[y * MW + x] = T_WATER;
                if (rnd() & 1) x += sx; else y += sy;
                if (rnd() % 5 == 0) x -= sx * (rnd() & 1);
            }
        }
    }
    /* start on a clear meadow tile near the middle, else any clear land */
    int best = 9999;
    for (int pass = 0; pass < 2 && best == 9999; pass++)
        for (int y = 1; y < MH - 1; y++)
            for (int x = 1; x < MW - 1; x++) {
                int d = (x - 24) * (x - 24) + (y - 24) * (y - 24);
                if (is_land(x, y) && !blocked(x, y) && (pass || TER(x, y) == T_MEADOW) && d < best) {
                    best = d; start_x = x; start_y = y;
                }
            }
#ifdef ISLE_TEST
    {
        const char *want = getenv("ISLE_START");          /* host preview: begin in a named biome */
        for (int i = 0; want && i < 7; i++)
            if (!strcmp(want, ter_name[i])) {
                int bd = 9999;
                for (int y = 1; y < MH - 1; y++)
                    for (int x = 1; x < MW - 1; x++) {
                        int d = (x - 24) * (x - 24) + (y - 24) * (y - 24);
                        if (TER(x, y) == i && !blocked(x, y) && d < bd) { bd = d; start_x = x; start_y = y; }
                    }
            }
    }
#endif
    connect();
    /* the treasure: one dig spot in each biome that can be reached, then random ones */
    nspots = 0;
    int want = 7 + rnd() % 4;
    for (int pass = 0; pass < 2; pass++)
        for (int t = 0; t < 6 && nspots < MAX_SPOTS; t++) {
            if (pass && nspots >= want)
                break;
            for (int tries = 0; tries < 500; tries++) {
                int x = rnd() % MW, y = rnd() % MH;
                if (!seen[y * MW + x] || blocked(x, y) || TER(x, y) == T_SEA || (pass == 0 && TER(x, y) != t))
                    continue;
                if (iabs(x - start_x) + iabs(y - start_y) < 4)
                    continue;
                bool close = false;
                for (int k = 0; k < nspots; k++)
                    if (iabs(spots[k].x - x) + iabs(spots[k].y - y) < 5)
                        close = true;
                if (close)
                    continue;
                spots[nspots].x = x; spots[nspots].y = y; spots[nspots].dug = 0;
                nspots++;
                break;
            }
        }
}

/* ------------------------------------------------------------ look */

enum { P_GR1, P_GR2, P_TUFT, P_FLR, P_FLY, P_FLW, P_FOR, P_TRD, P_TRL, P_TRUNK, P_WAT, P_WAT2, P_WATL, P_HIL1, P_HIL2,
       P_ROCK, P_SAND1, P_SAND2, P_SHELL, P_CAV1, P_CAV2, P_CAVD, P_SEA1, P_SEA2, P_DIRT, P_GOLD, P_HEART, N_P };
static const uint32_t rgbs[N_P] = {
    0x7cc05c, 0x70b455, 0x5aa046, 0xe8607c, 0xf6d870, 0xffffff, 0x3f8a4a, 0x2a6a3a, 0x4aa05a, 0x8a5a38, 0x5aa8e0, 0x4a94d0,
    0xa8d8f4, 0xb4a860, 0xa89c58, 0x8a8078, 0xf0dca0, 0xe8d08c, 0xf4a9b8, 0x6a6068, 0x5e545c, 0x2c2830, 0x3c7cc0, 0x4488cc,
    0x8a6040, 0xf6c64a, 0xf06a9a };
static fb_data pal[N_P];
static int phase;                         /* 0 day, 1 dusk or dawn, 2 night (real clock) */

static void set_palette(void)
{
    static const int mul[3][3] = { { 256, 256, 256 }, { 256, 205, 185 }, { 95, 115, 185 } };
    for (int i = 0; i < N_P; i++) {
        int r = ((rgbs[i] >> 16) & 255) * mul[phase][0] >> 8, g = ((rgbs[i] >> 8) & 255) * mul[phase][1] >> 8;
        int b = (rgbs[i] & 255) * mul[phase][2] >> 8;
        pal[i] = LCD_RGBPACK(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
    }
}

static void draw_tile(int tx, int ty, int sx, int sy, long t)
{
    uint8_t v = map[ty * MW + tx];
    uint32_t h = hash2(tx, ty, 11);
    bool bl = blocked(tx, ty);
    switch (v & 7) {
    case T_MEADOW:
        fwf_rect(sx, sy, TS, TS, pal[(h & 1) ? P_GR1 : P_GR2]);
        if (h % 7 == 0) { fwf_px(sx + 1 + (h >> 8) % 6, sy + 2 + (h >> 12) % 5, pal[P_TUFT]); fwf_px(sx + 2 + (h >> 8) % 5, sy + 2 + (h >> 12) % 5, pal[P_TUFT]); }
        if (h % 11 == 3) { fwf_px(sx + 3, sy + 3, pal[(h >> 5) & 1 ? P_FLR : P_FLY]); fwf_px(sx + 4, sy + 3, pal[P_FLW]); }
        break;
    case T_FOREST:
        fwf_rect(sx, sy, TS, TS, pal[P_FOR]);
        if (bl) {
            fwf_rect(sx + 1, sy, 6, 5, pal[P_TRD]);
            fwf_rect(sx + 2, sy + 1, 3, 2, pal[P_TRL]);
            fwf_rect(sx + 3, sy + 5, 2, 3, pal[P_TRUNK]);
        } else if (h % 9 == 0) {
            fwf_rect(sx + 3, sy + 4, 2, 2, pal[P_FLR]);
            fwf_px(sx + 3, sy + 6, pal[P_FLW]);
        }
        break;
    case T_HILLS:
        fwf_rect(sx, sy, TS, TS, pal[(h & 1) ? P_HIL1 : P_HIL2]);
        if (bl) {
            fwf_rect(sx + 1, sy + 2, 6, 5, pal[P_ROCK]);
            fwf_rect(sx + 2, sy + 2, 3, 1, pal[P_SAND1]);
        } else if (h % 5 == 0) {
            fwf_rect(sx + 1, sy + 5, 5, 1, pal[P_HIL2]);
        }
        break;
    case T_WATER:
        fwf_rect(sx, sy, TS, TS, pal[((tx + ty + t / 40) & 1) ? P_WAT : P_WAT2]);
        if ((h + t / 25) % 7 == 0)
            fwf_rect(sx + 1 + h % 3, sy + 3, 3, 1, pal[P_WATL]);
        break;
    case T_BEACH:
        fwf_rect(sx, sy, TS, TS, pal[(h & 1) ? P_SAND1 : P_SAND2]);
        if (h % 17 == 0) { fwf_px(sx + 3, sy + 4, pal[P_SHELL]); fwf_px(sx + 4, sy + 4, pal[P_SHELL]); }
        break;
    case T_CAVE:
        fwf_rect(sx, sy, TS, TS, pal[(h & 1) ? P_CAV1 : P_CAV2]);
        if (bl) {
            fwf_rect(sx + 1, sy + 2, 6, 5, pal[P_CAVD]);
            fwf_px(sx + 2, sy + 3, pal[P_ROCK]);
        } else if (h % 19 == 0) {
            fwf_rect(sx + 2, sy + 2, 4, 5, pal[P_CAVD]);
        }
        break;
    default:
        fwf_rect(sx, sy, TS, TS, pal[(h & 1) ? P_SEA1 : P_SEA2]);
        if ((h + t / 20) % 5 == 0)
            fwf_rect(sx + 1, sy + 3, 4, 1, pal[P_WATL]);
        break;
    }
}

/* ------------------------------------------------------------ game state */

static fb_data pet16[16 * 16];
static int species = 0, pets = 1, owned_mask;          /* from pet.txt */
static char pname[10] = "Pet";
static int energy = 80, e_start;
static int px, py, tx, ty, mdir = -1, mprog;           /* pixel position of the tile top-left, tile, moving */
static bool face_left;
static int steps, eunits, coins, happy_pt, happy_acc, likes_visits, last_like = 1;
static int found[ISLE_N], nfound;
static int egg_spot = -1, egg_species = -1;
static long frame;
static struct { int x, y, age; } hearts[3];
static const uint8_t like_tab[NSPECIES] = ISLE_LIKES;
static const uint8_t dislike_tab[NSPECIES] = ISLE_DISLIKES;

#define ISLE_NAME(id, slot, name, r, b, w, hint) name,
#define ISLE_RAR(id, slot, name, r, b, w, hint) r,
#define ISLE_BIO(id, slot, name, r, b, w, hint) b,
#define ISLE_WHEN(id, slot, name, r, b, w, hint) w,
static const char *const it_name[ISLE_N] = { ISLE_LIST(ISLE_NAME) };
static const uint8_t it_rar[ISLE_N] = { ISLE_LIST(ISLE_RAR) };
static const uint8_t it_bio[ISLE_N] = { ISLE_LIST(ISLE_BIO) };
static const uint8_t it_when[ISLE_N] = { ISLE_LIST(ISLE_WHEN) };

static void read_pet_txt(void)
{
    char b[200];
    int fd = rb->open(SAVE_DIR "/pet.txt", O_RDONLY);
    if (fd < 0)
        return;
    int n = (int)rb->read(fd, b, sizeof(b) - 1);
    rb->close(fd);
    if (n <= 0)
        return;
    b[n] = 0;
    for (char *p = b; *p; ) {
        if (starts(p, "name=")) {
            int i = 0;
            for (const char *q = p + 5; *q && *q != '\n' && i < 9; q++)
                pname[i++] = *q;
            pname[i] = 0;
        } else if (starts(p, "species_id=")) species = iatoi(p + 11) % NSPECIES;
        else if (starts(p, "energy=")) energy = iatoi(p + 7);
        else if (starts(p, "pets=")) pets = iatoi(p + 5);
        else if (starts(p, "owned=")) {
            for (const char *q = p + 6; *q >= '0' && *q <= '9'; ) {
                int id = iatoi(q);
                if (id >= 0 && id < ISLE_N) owned_mask |= 1 << id;
                while (*q >= '0' && *q <= '9') q++;
                if (*q != ',') break;
                q++;
            }
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    if (energy < 0) energy = 0;
    if (energy > 100) energy = 100;
}

/* ------------------------------------------------------------ drawing */

static int camx, camy;

static void heart_px(int x, int y)
{
    fwf_rect(x, y, 2, 2, pal[P_HEART]); fwf_rect(x + 3, y, 2, 2, pal[P_HEART]);
    fwf_rect(x, y + 1, 5, 2, pal[P_HEART]); fwf_rect(x + 1, y + 3, 3, 1, pal[P_HEART]); fwf_px(x + 2, y + 4, pal[P_HEART]);
}

static int cur_biome_bit(void) { return 1 << TER(tx, ty); }

static void draw_all(void)
{
    int ppx = px + (mdir == 1 ? mprog : mdir == 3 ? -mprog : 0);
    int ppy = py + (mdir == 2 ? mprog : mdir == 0 ? -mprog : 0);
    camx = ppx + 4 - VW / 2;
    camy = ppy + 4 - VH / 2;
    if (camx < 0) camx = 0;
    if (camy < 0) camy = 0;
    if (camx > MW * TS - VW) camx = MW * TS - VW;
    if (camy > MH * TS - VH) camy = MH * TS - VH;
    for (int y = camy / TS; y <= (camy + VH - 1) / TS && y < MH; y++)
        for (int x = camx / TS; x <= (camx + VW - 1) / TS && x < MW; x++) {
            int sx = x * TS - camx, sy = y * TS - camy + VOY;
            draw_tile(x, y, sx, sy, frame * 4);
        }
    for (int i = 0; i < nspots; i++) {
        int sx = spots[i].x * TS - camx, sy = spots[i].y * TS - camy + VOY;
        if (sx < -TS || sx >= VW || sy < VOY - TS || sy >= LCD_HEIGHT)
            continue;
        if (spots[i].dug) {
            fwf_rect(sx + 1, sy + 4, 6, 3, pal[P_DIRT]);
        } else {
            bool big = (frame / 8 + i) & 1;
            fwf_px(sx + 4, sy + 3, pal[P_GOLD]);
            fwf_px(sx + 3, sy + 3, pal[P_GOLD]);
            if (big) { fwf_px(sx + 3, sy + 1, pal[P_GOLD]); fwf_px(sx + 3, sy + 5, pal[P_GOLD]); fwf_px(sx + 1, sy + 3, pal[P_GOLD]); fwf_px(sx + 5, sy + 3, pal[P_GOLD]); }
            fwf_px(sx + 2, sy + 2, C_WHITE);
        }
    }
    /* the pet: 16 px, feet on the tile; two walking frames, a fidget when unhappy */
    int bit = cur_biome_bit();
    bool liked = like_tab[species] & bit, disliked = dislike_tab[species] & bit;
    int bob = mdir >= 0 && ((mprog / 2) & 1) ? 1 : 0;
    int jit = disliked && ((frame / 3) & 1) ? 1 : 0;
    fwf_blit(ppx - camx - 4 + jit, ppy - camy + VOY - 11 - bob, 16, 16, pet16, face_left ^ (mdir >= 0 && bob));
    for (int i = 0; i < 3; i++)
        if (hearts[i].age > 0) {
            heart_px(hearts[i].x - camx, hearts[i].y - camy + VOY - hearts[i].age / 3);
            hearts[i].age--;
        }
    if (liked && frame % 22 == 0)
        for (int i = 0; i < 3; i++)
            if (hearts[i].age <= 0) { hearts[i].x = ppx - 2 + (int)(rnd() % 8); hearts[i].y = ppy - 12; hearts[i].age = 30; break; }
    /* status strip */
    fwf_rect(0, 0, LCD_WIDTH, VOY, C_CREAM);
    fwf_rect(0, VOY - 1, LCD_WIDTH, 1, C_BROWN);
    fwf_rect(3, 3, 42, 7, C_BROWN);
    fwf_rect(4, 4, 40, 5, C_SAND);
    fwf_rect(4, 4, energy * 40 / 100, 5, energy > 40 ? C_GREEN : energy > 20 ? C_GOLD : C_RED);
    fwf_text(50, 3, ter_name[TER(tx, ty)], C_BROWN);
    if (liked) heart_px(50 + fwf_tw(ter_name[TER(tx, ty)]) + 4, 4);
    {
        char b[12];
        rb->snprintf(b, sizeof(b), "%d", nfound);
        fwf_text(LCD_WIDTH - 4 - fwf_tw(b), 3, b, C_ORANGE);
        fwf_px(LCD_WIDTH - 12 - fwf_tw(b), 6, C_GOLD);
        fwf_rect(LCD_WIDTH - 13 - fwf_tw(b), 5, 3, 3, C_GOLD);
    }
}

static void wait_ticks(int ticks, bool skip)
{
    long dl = *rb->current_tick + FRAME, end = *rb->current_tick + ticks;
    while (TIME_AFTER(end, *rb->current_tick) && !fwf_usb) {
        fwf_pump(&dl);
        if (skip && fwf_sel && TIME_AFTER(*rb->current_tick, end - ticks + HZ / 2))
            break;
    }
}

/* a message box over the map (legend = sparkles) */
static void say(const char *a, const char *b, bool legend)
{
    int w = LCD_WIDTH - 16, h = b ? 44 : 32, y = 54;
    for (int f = 0; f < (legend ? 26 : 14) && !fwf_usb; f++) {
        fwf_panel(8, y, w, h, C_CREAM);
        fwf_textc(LCD_WIDTH / 2, y + 7, a, legend ? C_ORANGE : C_BROWN);
        if (b)
            fwf_textc(LCD_WIDTH / 2, y + 7 + font_h + 5, b, C_BROWN);
        if (legend) {
            int k = f & 3;
            for (int i = 0; i < 4; i++) {
                int sx = 14 + i * 33 + (k + i) % 3, sy = y + 4 + ((k * 5 + i * 7) % (h - 10));
                fwf_px(sx, sy, C_GOLD); fwf_px(sx - 1, sy, C_GOLD); fwf_px(sx + 1, sy, C_GOLD); fwf_px(sx, sy - 1, C_GOLD); fwf_px(sx, sy + 1, C_GOLD);
            }
        }
        rb->lcd_update();
        wait_ticks(HZ / 8, false);
        if (f > 8 && fwf_sel)
            break;
    }
    wait_ticks(HZ / 3, false);
}

/* ------------------------------------------------------------ digging */

static int pick_item(int rarity, int biome_bit)
{
    int cand[ISLE_N], n = 0;
    for (int i = 0; i < ISLE_N; i++) {
        if (it_rar[i] != rarity || !(it_bio[i] & biome_bit))
            continue;
        if (it_when[i] == 1 && phase != 2) continue;
        if (it_when[i] == 2 && phase == 2) continue;
        if (owned_mask & (1 << i)) continue;
        bool got = false;
        for (int k = 0; k < nfound; k++)
            if (found[k] == i) got = true;
        if (!got)
            cand[n++] = i;
    }
    return n ? cand[rnd() % n] : -1;
}

static void dig(int si)
{
    char b[40];
    int bit = 1 << TER(spots[si].x, spots[si].y);
    bool liked = like_tab[species] & bit;
    spots[si].dug = 1;
    energy = energy > 2 ? energy - 2 : 0;
    for (int f = 0; f < 10; f++) {                      /* a little dig animation */
        draw_all();
        for (int i = 0; i < 4; i++)
            fwf_px(px - camx + 3 + (int)((f * 3 + i * 5) % 9) - 4, py - camy + VOY + 4 - (int)((f + i) % 5), pal[P_DIRT]);
        rb->lcd_update();
        wait_ticks(HZ / 12, false);
    }
    if (si == egg_spot && nfound < ISLE_N + 1 && egg_species >= 0) {
        say("An egg!", "It looks warm", true);
        return;
    }
    int roll = (int)(rnd() % 1000), leg = liked ? 18 : 8, rare = liked ? 260 : 140, it = -1;
    bool legend = false;
#ifdef ISLE_TEST
    if (getenv("ISLE_LOOT")) roll = iatoi(getenv("ISLE_LOOT"));      /* host preview: force a roll (0 = legendary) */
#endif
    if (roll < leg) { it = pick_item(2, bit); legend = it >= 0; }
    if (it < 0 && roll < leg + rare) it = pick_item(1, bit);
    if (it >= 0) {
        found[nfound++] = it;
        say(legend ? "Legendary find!" : "You found:", it_name[it], legend);
        happy_pt += 2;
        return;
    }
    if (roll < leg + rare + 150) {                      /* a snack: cheers the pet up */
        happy_pt += 2;
        say("A tasty snack!", "+2 happy", false);
        return;
    }
    int c = (3 + (int)(rnd() % 9)) * (liked ? 2 : 1);
    coins += c;
    rb->snprintf(b, sizeof(b), "+%d coins", c);
    say("Shiny coins!", b, false);
}

/* ------------------------------------------------------------ the trip */

static bool prompt_home(void)
{
    long dl = *rb->current_tick + FRAME;
    for (;;) {
        fwf_panel(8, 48, LCD_WIDTH - 16, 58, C_CREAM);
        fwf_textc(LCD_WIDTH / 2, 55, "Head home?", C_ORANGE);
        fwf_textc(LCD_WIDTH / 2, 70, "LEFT: go home", C_BROWN);
        fwf_textc(LCD_WIDTH / 2, 84, "OK: keep exploring", C_BROWN);
        rb->lcd_update();
        fwf_pump(&dl);
        if (fwf_usb) return true;
        if (fwf_dir == 3) return true;
        if (fwf_sel) return false;
    }
}

static void write_result(void)
{
    char b[160];
    int n, spent = e_start - energy;
    if (happy_pt < 0) happy_pt = 0;
    if (happy_pt > 30) happy_pt = 30;
    if (coins > 500) coins = 500;
    n = rb->snprintf(b, sizeof(b), "coins=%d\nhappy=%d\ngame=" GAME "\nenergy=%d\nbiome_likes=%d\n", coins, happy_pt, -spent, likes_visits);
    if (nfound) {
        n += rb->snprintf(b + n, sizeof(b) - n, "found=");
        for (int i = 0; i < nfound; i++)
            n += rb->snprintf(b + n, sizeof(b) - n, i ? ",%d" : "%d", found[i]);
        n += rb->snprintf(b + n, sizeof(b) - n, "\n");
    }
    if (egg_spot >= 0 && spots[egg_spot].dug)
        n += rb->snprintf(b + n, sizeof(b) - n, "egg=%d\n", egg_species);
    fwf_write_str(SAVE_DIR "/result.txt", b);
}

static void trip(void)
{
    long dl = *rb->current_tick + FRAME;
    const char *why = NULL;
    for (;;) {
        fwf_pump(&dl);
        frame++;
        if (fwf_usb)
            return;
        if (mdir < 0 && fwf_sel) {
            int si = -1;
            for (int i = 0; i < nspots; i++)
                if (spots[i].x == tx && spots[i].y == ty)
                    si = i;
            if (si >= 0 && !spots[si].dug) {
                dig(si);
            } else if (si >= 0) {
                say("Nothing more", "here", false);
            } else {
                draw_all();
                if (prompt_home() || fwf_usb)
                    return;
            }
            dl = *rb->current_tick + FRAME;
        }
        /* movement: 1 px a frame, a tile at a time, keys held keep it going */
        if (mdir < 0) {
            int st = rb->button_status(), d = -1;
            if (st & BUTTON_UP) d = 0; else if (st & BUTTON_DOWN) d = 2;
            else if (st & BUTTON_LEFT) d = 3; else if (st & BUTTON_RIGHT) d = 1;
            else if (fwf_dir >= 0) d = fwf_dir;
            if (d >= 0) {
                static const signed char DXT[4] = { 0, 1, 0, -1 }, DYT[4] = { -1, 0, 1, 0 };
                if (d == 1) face_left = false;
                if (d == 3) face_left = true;
                if (!blocked(tx + DXT[d], ty + DYT[d])) { mdir = d; mprog = 0; }
            }
        } else {
            static const signed char DXT[4] = { 0, 1, 0, -1 }, DYT[4] = { -1, 0, 1, 0 };
            mprog++;
            if (mprog >= TS) {
                tx += DXT[mdir]; ty += DYT[mdir];
                px = tx * TS; py = ty * TS;
                mdir = -1; mprog = 0;
                steps++;
                int bit = cur_biome_bit();
                bool liked = like_tab[species] & bit, disliked = dislike_tab[species] & bit;
                eunits += disliked ? 4 : 3;
                while (eunits >= 8) { eunits -= 8; if (energy > 0) energy--; }
                if (liked && !last_like) likes_visits++;
                last_like = liked;
                if ((steps % 12) == 0) happy_acc += liked ? 2 : disliked ? -1 : 0;
                if (happy_acc >= 2) { happy_acc -= 2; happy_pt++; }
                if (happy_acc <= -2) { happy_acc += 2; if (happy_pt > 0) happy_pt--; }
            }
        }
        draw_all();
        rb->lcd_update();
        if (mdir < 0 && energy <= 10) {
            why = "is sleepy now";
        } else {
            int left = 0;
            for (int i = 0; i < nspots; i++) left += !spots[i].dug;
            if (!left && mdir < 0)
                why = "found it all";
        }
        if (why) {
            char b[24];
            rb->snprintf(b, sizeof(b), "%s %s", pname, why);
            say(b, "Time to head home!", false);
            return;
        }
    }
}

enum plugin_status plugin_start(const void *param)
{
    uint32_t seed;
    (void)param;
    fwf_init();
    fwf_load_pet();
    fwf_pet_scaled(pet16, 16);
    read_pet_txt();
    e_start = energy;
    {
        struct tm *tm = rb->get_time();
        int hr = tm ? tm->tm_hour : 12;
        seed = (uint32_t)*rb->current_tick * 2654435761u + (tm ? (uint32_t)(tm->tm_sec + tm->tm_min * 60 + tm->tm_hour * 3600 + tm->tm_yday * 86400) : 7u);
        phase = (hr >= 21 || hr < 6) ? 2 : (hr >= 19 || hr < 8) ? 1 : 0;
#ifdef ISLE_TEST
        if (getenv("ISLE_HOUR")) { hr = iatoi(getenv("ISLE_HOUR")); phase = (hr >= 21 || hr < 6) ? 2 : (hr >= 19 || hr < 8) ? 1 : 0; }
        if (getenv("ISLE_SEED")) seed = iatoi(getenv("ISLE_SEED"));
#endif
    }
    set_palette();
    gen(seed);
    tx = start_x; ty = start_y;
#ifdef ISLE_TEST
    {
        const char *w = getenv("ISLE_ONSPOT");            /* host preview: stand on a dig spot of this biome */
        for (int i = 0; w && i < nspots; i++)
            if (!strcmp(w, ter_name[TER(spots[i].x, spots[i].y)])) { tx = spots[i].x; ty = spots[i].y; break; }
    }
#endif
    px = tx * TS; py = ty * TS;
    last_like = !(like_tab[species] & cur_biome_bit());      /* starting in a liked place counts once */
    if (like_tab[species] & cur_biome_bit()) { likes_visits = 1; last_like = 1; }
    if (pets < ISLE_MAX_PETS && rnd() % 100 < 3) {
        egg_spot = rnd() % nspots;
        int bit = 1 << TER(spots[egg_spot].x, spots[egg_spot].y), cand[NSPECIES], n = 0;
        for (int i = 0; i < NSPECIES; i++)
            if (like_tab[i] & bit) cand[n++] = i;
        egg_species = n ? cand[rnd() % n] : (int)(rnd() % NSPECIES);
    }
#ifdef ISLE_TEST
    if (getenv("ISLE_EGG") && pets < ISLE_MAX_PETS) { egg_spot = 0; egg_species = 3; }
#endif
    fwf_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, C_NAVY);
    fwf_panel(10, 50, LCD_WIDTH - 20, 50, C_CREAM);
    fwf_textc(LCD_WIDTH / 2, 58, "Woodland Isle", C_ORANGE);
    fwf_textc(LCD_WIDTH / 2, 72, "A new island appears!", C_BROWN);
    fwf_textc(LCD_WIDTH / 2, 84, phase == 2 ? "It is night..." : "Find the sparkles", C_GREY);
    rb->lcd_update();
    wait_ticks(HZ * 2, true);
    if (!fwf_usb)
        trip();
    write_result();
    return fwf_usb ? PLUGIN_USB_CONNECTED : PLUGIN_OK;
}
