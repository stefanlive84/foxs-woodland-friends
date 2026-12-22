/* Arcade: the other Woodland games, installed as separate plugins in
 * /.rockbox/rocks/games/fwf/. Before one starts the pet is saved and its picture is
 * handed over in /.rockbox/woodland/pet.raw + pet.txt; afterwards result.txt is
 * read back for the coins and happiness it earned. */
#include "woodland.h"

#define FWF_DIR  "/.rockbox/rocks/games/fwf/"
#define WG_DIR   "/.rockbox/woodland"
#define N_GAMES  4

static const struct { const char *file, *name; } games[N_GAMES] = {
    { "fwf_burrow.rock",  "Berry Burrow" },
    { "fwf_breaker.rock", "Leaf Breaker" },
    { "fwf_tumble.rock",  "Leaf Tumble" },
    { "fwf_studio.rock",  "Pixel Studio" },
};

/* pet.raw: 32x32 RGB565 little-endian, 0xF81F transparent; pet.txt: name and species */
static bool write_pet_files(void)
{
    uint8_t row[64];
    char b[48];
    rb->mkdir("/.rockbox");
    rb->mkdir(WG_DIR);
    int fd = rb->open(WG_DIR "/pet.raw", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0)
        return false;
    gfx_pet_raw_begin(&sv.look);
    for (int y = 0; y < 32; y++) {
        gfx_pet_raw_row(y, row);
        rb->write(fd, row, sizeof(row));
    }
    rb->close(fd);
    fd = rb->open(WG_DIR "/pet.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0)
        return false;
    int n = rb->snprintf(b, sizeof(b), "name=%s\nspecies=%s\n", sv.name, wg_sp_name[sv.look.species]);
    rb->write(fd, b, n);
    rb->close(fd);
    return true;
}

/* result.txt: lines "key=value". coins (0..500) and happy (0..30) as before; optional
 * game=burrow|breaker|tumble|studio, level=N, score=N, lines=N, designs=N feed the badges.
 * Unknown keys are ignored. Returns the coins earned (0 if there is no file). */
static int read_result(void)
{
    char b[160], game[12];
    int coins = 0, happy = 0, level = 0, score = 0, lines = 0, designs = 0;
    game[0] = 0;
    int fd = rb->open(WG_DIR "/result.txt", O_RDONLY);
    if (fd < 0)
        return 0;
    ssize_t n = rb->read(fd, b, sizeof(b) - 1);
    rb->close(fd);
    rb->remove(WG_DIR "/result.txt");
    if (n <= 0)
        return 0;
    b[n] = 0;
    for (char *p = b; *p; ) {
        if (!rb->strncmp(p, "coins=", 6))
            coins = rb->atoi(p + 6);
        else if (!rb->strncmp(p, "happy=", 6))
            happy = rb->atoi(p + 6);
        else if (!rb->strncmp(p, "level=", 6))
            level = rb->atoi(p + 6);
        else if (!rb->strncmp(p, "score=", 6))
            score = rb->atoi(p + 6);
        else if (!rb->strncmp(p, "lines=", 6))
            lines = rb->atoi(p + 6);
        else if (!rb->strncmp(p, "designs=", 8))
            designs = rb->atoi(p + 8);
        else if (!rb->strncmp(p, "game=", 5)) {
            int i = 0;
            for (const char *q = p + 5; *q && *q != '\n' && *q != '\r' && i < (int)sizeof(game) - 1; q++)
                game[i++] = *q;
            game[i] = 0;
        }
        while (*p && *p != '\n')
            p++;
        if (*p)
            p++;
    }
    coins = coins < 0 ? 0 : coins > 500 ? 500 : coins;
    happy = happy < 0 ? 0 : happy > 30 ? 30 : happy;
    wg_add_coins(coins);
    pet_add(N_HAPPY, happy * 10);            /* happy is in points of the 0..100 bar */
    note_arcade(game[0] ? game : NULL, level, score, lines, designs);
    return coins;
}

static void launch(const char *path)
{
    char msg[24];
    pet_save();
    if (music_playing() || (rb->audio_status() & AUDIO_STATUS_PLAY)) {
        wg_message("Music pauses", "while you play", 2 * HZ);
        music_stop();
    }
    if (!write_pet_files()) {
        wg_message("Can't start the", "game: card full?", 2 * HZ);
        return;
    }
    rb->remove(WG_DIR "/result.txt");
    plugin_load(path, NULL);
    gfx_init();                               /* the game left its own font and drawing state */
    gfx_design_changed();                     /* Pixel Studio may have changed the designs */
    rb->button_clear_queue();
    int coins = read_result();
    pet_count_designs();
    pet_save();
    woodland_tools_tick();
    if (coins > 0) {
        rb->snprintf(msg, sizeof(msg), "+%d coins", coins);
        wg_message(msg, "Well played!", 2 * HZ);
    }
    wg_toasts();
}

void arcade_run(void)
{
    struct li it[N_GAMES];
    int idx[N_GAMES], n = 0, sel = 0;
    char path[64];
    for (;;) {
        n = 0;
        for (int i = 0; i < N_GAMES; i++) {
            rb->snprintf(path, sizeof(path), FWF_DIR "%s", games[i].file);
            if (!rb->file_exists(path))
                continue;
            rb->strlcpy(it[n].text, games[i].name, sizeof(it[n].text));
            it[n].right[0] = 0;
            it[n].icon = i == 3 ? IC_STAR : IC_BALL;
            idx[n++] = i;
        }
        if (!n) {
            wg_message("No games installed", "yet", 2 * HZ);
            return;
        }
        sel = run_list("Arcade", it, n, 22, sel < n ? sel : 0, 18, NULL, true);
        if (sel < 0)
            return;
        rb->snprintf(path, sizeof(path), FWF_DIR "%s", games[idx[sel]].file);
        launch(path);
    }
}
