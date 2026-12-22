/* Music room: browse /Music on the card and play it through Rockbox's own
 * playlist and audio engine. Nothing of Rockbox's UI is shown; playback goes on
 * while the pet is looked after. */
#include "woodland.h"

#define MUSIC_ROOT "/Music"
#define MAX_ENTS   64

struct ment { char name[28]; bool dir; };

static struct ment ents[MAX_ENTS];
static int nents;
static char cwd[80] = MUSIC_ROOT;
static bool shuffle_on;
static struct li rows[MAX_ENTS + 4];
static struct playlist_track_info tinfo;

bool music_playing(void)
{
    int s = rb->audio_status();
    return (s & AUDIO_STATUS_PLAY) && !(s & AUDIO_STATUS_PAUSE);
}

void music_stop(void)
{
    if (rb->audio_status() & AUDIO_STATUS_PLAY)
        rb->audio_stop();
}

static bool is_audio(const char *n)
{
    static const char *const ext[] = { "mp3", "ogg", "flac", "wav", "m4a" };
    const char *dot = rb->strrchr(n, '.');
    if (!dot)
        return false;
    for (unsigned i = 0; i < sizeof(ext) / sizeof(ext[0]); i++)
        if (!rb->strcasecmp(dot + 1, ext[i]))
            return true;
    return false;
}

static int ent_cmp(const void *a, const void *b)
{
    const struct ment *x = a, *y = b;
    if (x->dir != y->dir)
        return x->dir ? -1 : 1;
    return rb->strcasecmp(x->name, y->name);
}

/* fill ents[] with the folders and songs of cwd; false if it can't be read */
static bool scan(void)
{
    DIR *d = rb->opendir(cwd);
    struct dirent *e;
    nents = 0;
    if (!d)
        return false;
    while (nents < MAX_ENTS && (e = rb->readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        bool isdir = rb->dir_get_info(d, e).attribute & ATTR_DIRECTORY;
        if (!isdir && !is_audio(e->d_name))
            continue;
        rb->strlcpy(ents[nents].name, e->d_name, sizeof(ents[nents].name));
        ents[nents].dir = isdir;
        nents++;
    }
    rb->closedir(d);
    rb->qsort(ents, nents, sizeof(ents[0]), ent_cmp);
    return true;
}

/* shorten s to fit w pixels */
static void fit(char *dst, size_t n, const char *s, int w)
{
    rb->strlcpy(dst, s, n);
    while (dst[0] && gfx_text_w(dst) > w) {
        size_t l = rb->strlen(dst);
        dst[l - 1] = 0;
    }
}

/* replace the current playlist by a folder and start it; false if it holds no songs */
static bool start_folder(const char *dir, bool recurse, const char *first)
{
    struct playlist_insert_context ctx;
    int idx = 0;
    rb->audio_stop();
    if (rb->playlist_remove_all_tracks(NULL) != 0 || rb->playlist_create(NULL, NULL) != 0)
        return false;
    if (rb->playlist_insert_context_create(NULL, &ctx, PLAYLIST_INSERT_LAST, false, false) < 0) {
        rb->playlist_insert_context_release(&ctx);
        return false;
    }
    rb->playlist_insert_directory(NULL, dir, PLAYLIST_INSERT_LAST, false, recurse, &ctx);
    rb->playlist_insert_context_release(&ctx);
    int n = rb->playlist_amount();
    if (n <= 0)
        return false;
    if (first) {
        idx = -1;
        for (int i = 0; i < n; i++) {
            if (rb->playlist_get_track_info(rb->playlist_get_current(), i, &tinfo) < 0)
                continue;
            const char *base = rb->strrchr(tinfo.filename, '/');
            if (!rb->strcmp(base ? base + 1 : tinfo.filename, first)) {
                idx = i;
                break;
            }
        }
        if (idx < 0)
            idx = 0;
    }
    rb->global_settings->repeat_mode = REPEAT_ALL;
    if (shuffle_on)
        idx = rb->playlist_shuffle(*rb->current_tick, first ? idx : -1);
    rb->playlist_start(idx, 0, 0);
    return true;
}

static int vol_step(void)
{
    int st = (rb->sound_max(SOUND_VOLUME) - rb->sound_min(SOUND_VOLUME)) / 10;
    return st < 1 ? 1 : st;
}

static void volume_step(int d)
{
    int lo = rb->sound_min(SOUND_VOLUME), hi = rb->sound_max(SOUND_VOLUME);
    int v = rb->global_status->volume + d * vol_step();
    v = v < lo ? lo : v > hi ? hi : v;
    rb->sound_set(SOUND_VOLUME, v);
    rb->global_status->volume = v;
}

static void mmss(char *b, size_t n, unsigned long ms)
{
    rb->snprintf(b, n, "%d:%02d", (int)(ms / 60000), (int)(ms / 1000 % 60));
}

/* now playing: a small list like every other screen (volume is the only row
 * where Left/Right change a value) */
static void now_playing(void)
{
    static const int8_t sway[8] = { 0, 3, 5, 3, 0, -3, -5, -3 };
    int sel = 0;
    for (;;) {
        char t1[40], t2[40], tm[24], a[12], b[12], row[30];
        struct mp3entry *id = rb->audio_current_track();
        int st = rb->audio_status();
        bool play = (st & AUDIO_STATUS_PLAY) && !(st & AUDIO_STATUS_PAUSE);
        long t = *rb->current_tick;
        int lo = rb->sound_min(SOUND_VOLUME), hi = rb->sound_max(SOUND_VOLUME);
        int lvl = hi > lo ? ((rb->global_status->volume - lo) * 10 + (hi - lo) / 2) / (hi - lo) : 0;
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Now playing", col_cream);
        gfx_icon(IC_NOTE, 6, 2);
        gfx_icon(IC_NOTE, WG_W - 22, 2);
        gfx_panel(2, 22, WG_W - 4, 46, col_cream);
        int dx = play ? sway[(t / (HZ / 6)) & 7] / 2 : 0, dy = (play && ((t / (HZ / 6)) & 1)) ? -2 : 0;
        gfx_pet(8 + dx, 26 + dy, 32, &sv.look, play ? FACE_HAPPY : FACE_NEUTRAL, false);
        t1[0] = t2[0] = tm[0] = 0;
        if (id) {
            const char *base = rb->strrchr(id->path, '/');
            fit(t1, sizeof(t1), id->title && id->title[0] ? id->title : (base ? base + 1 : id->path), 76);
            if (id->artist && id->artist[0])
                fit(t2, sizeof(t2), id->artist, 76);
            mmss(a, sizeof(a), id->elapsed);
            mmss(b, sizeof(b), id->length);
            rb->snprintf(tm, sizeof(tm), "%s/%s", a, b);
        } else {
            rb->strlcpy(t1, "Stopped", sizeof(t1));
        }
        gfx_text(46, 27, t1, col_brown);
        gfx_text(46, 37, t2, col_grey);
        gfx_text(46, 48, tm, col_brown);
        gfx_bar(8, 59, WG_W - 16, 6, id ? (int)(id->elapsed >> 4) : 0, id && id->length ? (int)(id->length >> 4) + 1 : 1, col_orange);
        gfx_panel(2, 72, WG_W - 4, 86, col_cream);
        for (int r = 0; r < 6; r++) {
            int y = 75 + r * 13;
            if (r == sel)
                gfx_rrect(4, y, WG_W - 8, 12, 2, col_sel);
            switch (r) {
            case 0: rb->strlcpy(row, play ? "Pause" : "Play", sizeof(row)); break;
            case 1: rb->strlcpy(row, "Next song", sizeof(row)); break;
            case 2: rb->strlcpy(row, "Previous song", sizeof(row)); break;
            case 3: rb->snprintf(row, sizeof(row), "Volume  < %d >", lvl); break;
            case 4: rb->snprintf(row, sizeof(row), "Shuffle: %s", shuffle_on ? "On" : "Off"); break;
            default: rb->strlcpy(row, "< Back", sizeof(row)); break;
            }
            gfx_text(8, y + 2, row, col_brown);
        }
        gfx_update();
        int k = wg_key(HZ / 8);
        if (k == K_UP) sel = (sel + 5) % 6;
        else if (k == K_DOWN) sel = (sel + 1) % 6;
        else if (k == K_LEFT && sel == 3) volume_step(-1);
        else if (k == K_RIGHT && sel == 3) volume_step(1);
        else if (k == K_BACK || k == K_LEFT) return;
        else if (k == K_OK) {
            if (sel == 0) {
                if (st & AUDIO_STATUS_PAUSE) rb->audio_resume();
                else if (st & AUDIO_STATUS_PLAY) rb->audio_pause();
                else if (rb->playlist_amount() > 0) rb->playlist_start(0, 0, 0);
            } else if (sel == 1) rb->audio_next();
            else if (sel == 2) rb->audio_prev();
            else if (sel == 3) volume_step(1);
            else if (sel == 4) shuffle_on = !shuffle_on;   /* used the next time a folder starts */
            else return;
        }
    }
}

static void empty_notice(void)
{
    for (;;) {
        gfx_scene(false);
        gfx_panel(2, 2, WG_W - 4, 16, col_orange);
        gfx_text_c(WG_W / 2, 6, "Music", col_cream);
        gfx_panel(6, 34, WG_W - 12, 74, col_cream);
        gfx_icon(IC_NOTE, 56, 40);
        gfx_text_c(WG_W / 2, 60, "No songs yet!", col_brown);
        gfx_text_c(WG_W / 2, 74, "Copy songs into the", col_brown);
        gfx_text_c(WG_W / 2, 84, "Music folder from", col_brown);
        gfx_text_c(WG_W / 2, 94, "a computer.", col_brown);
        gfx_rrect(34, 120, 60, 16, 3, col_orange);
        gfx_text_c(WG_W / 2, 124, "< Back", col_cream);
        gfx_update();
        int k = wg_key(HZ / 2);
        if (k == K_OK || k == K_LEFT || k == K_BACK)
            return;
    }
}

void music_room(void)
{
    int sel = 0;
    rb->strlcpy(cwd, MUSIC_ROOT, sizeof(cwd));
    for (;;) {
        bool root = !rb->strcmp(cwd, MUSIC_ROOT);
        if (!scan() || nents == 0) {
            if (root) {
                empty_notice();
                return;
            }
            nents = 0;
        }
        bool active = rb->audio_status() & AUDIO_STATUS_PLAY;
        int n = 0, first_ent;
        if (active) {
            rb->strlcpy(rows[n].text, "Now playing >", sizeof(rows[n].text));
            rows[n].right[0] = 0; rows[n].icon = IC_NOTE; n++;
        }
        rb->strlcpy(rows[n].text, "Play this folder", sizeof(rows[n].text));
        rows[n].right[0] = 0; rows[n].icon = -1; n++;
        rb->snprintf(rows[n].text, sizeof(rows[n].text), "Shuffle: %s", shuffle_on ? "On" : "Off");
        rows[n].right[0] = 0; rows[n].icon = -1; n++;
        first_ent = n;
        for (int i = 0; i < nents; i++, n++) {
            char tmp[30];
            rb->snprintf(tmp, sizeof(tmp), "%s%s", ents[i].dir ? "> " : "", ents[i].name);
            fit(rows[n].text, sizeof(rows[n].text), tmp, 108);
            rows[n].right[0] = 0;
            rows[n].icon = -1;
        }
        const char *base = rb->strrchr(cwd, '/');
        char title[24];
        fit(title, sizeof(title), root ? "Music" : (base ? base + 1 : cwd), 100);
        if (sel >= n)
            sel = 0;
        int r = run_list(title, rows, n, 22, sel, 12, NULL, true);
        sel = r < 0 ? 0 : r;
        if (r < 0) {                              /* back: up a folder, or out of the room */
            if (root)
                return;
            char *slash = rb->strrchr(cwd, '/');
            if (slash)
                *slash = 0;
            sel = 0;
            continue;
        }
        if (active && r == 0) {
            now_playing();
            continue;
        }
        int k = r - (active ? 1 : 0);
        if (k == 0) {
            if (start_folder(cwd, true, NULL))
                now_playing();
            else
                wg_message("No songs here", NULL, HZ * 2);
        } else if (k == 1) {
            shuffle_on = !shuffle_on;
        } else {
            struct ment *e = &ents[r - first_ent];
            if (e->dir) {
                if (rb->strlen(cwd) + rb->strlen(e->name) + 2 < sizeof(cwd)) {
                    rb->strlcat(cwd, "/", sizeof(cwd));
                    rb->strlcat(cwd, e->name, sizeof(cwd));
                    sel = 0;
                }
            } else if (start_folder(cwd, false, e->name)) {
                now_playing();
            } else {
                wg_message("Can't play that", NULL, HZ * 2);
            }
        }
    }
}

/* counts a song once it has played for 10 s (a new title, so repeat-one does not farm badges) */
void music_poll(void)
{
    static uint32_t counted;
    int st = rb->audio_status();
    if (!(st & AUDIO_STATUS_PLAY) || (st & AUDIO_STATUS_PAUSE))
        return;
    struct mp3entry *id = rb->audio_current_track();
    if (!id)
        return;
    if (id->elapsed < 2000) {
        counted = 0;
        return;
    }
    if (id->elapsed < 10000)
        return;
    uint32_t h = 2166136261u;
    for (const char *p = id->path; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    if (h && h != counted) {
        counted = h;
        if (sv.songs < 65535)
            sv.songs++;
    }
}
