# Fox's Woodland Friends (linked into the YP3 firmware core)

An original chibi virtual-pet game for the Smartlink SL6801 "YP3" (128x160, d-pad).
It is meant to be the only thing the player sees: launch it at boot, and when it
exits the firmware powers off. There is no "Quit": the last menu entry is
**Sleep / Off**, which saves and returns.

## Play
Choose one of 10 animals (fox, hedgehog, owl, rabbit, deer, squirrel, badger, frog, bear cub, mouse;
8 colours, 5 eye colours, markings, a tail/ear style, 16 wearables in 5 slots, name with the d-pad). The egg hatches after 5 minutes, then the pet grows: baby, child (12 h),
teen (2 days), adult (5 days). Needs (hunger, happy, energy, clean) fall in real time,
also while the player is off (catch-up is capped at 10 h). Nothing dies: a neglected
pet just looks sad or sulky. Play "Acorn Catch" for coins; spend them in the shop.

## Controls (5-key player: d-pad + centre; Vol keys also work if present)
Left = back on every screen where Left/Right do not change a value; those screens
have a "< Back" row. Lists end with "< Back". Music now-playing is a list: Play/Pause,
Next, Previous, Volume (Left/Right on that row only), Shuffle, Back.

## Controls (old table)
| key | does |
|---|---|
| Left / Right | move the action cursor, change values |
| Up / Down | move in lists, change letters |
| Select (centre) | OK |
| Vol- (or Power tap) | back |
| Vol+ | More menu (wardrobe, shop, school hours, about, new pet, Sleep / Off) |

Main icons: Feed, Play, Sleep (lights off; OK wakes), Wash (scrub Left/Right), More.

## School hours
More > School hours: Mon-Fri window (default 08:00-15:00, off). Needs and age freeze inside it.
The RTC is read as local time. If the clock is before 2025 or runs backwards the game
just resumes, with no penalty.

## Save file: /.rockbox/woodland/save.dat
`struct wg_save` in woodland.h (version 2; version 1 files are migrated on load) (little-endian, native packing): magic "WOOD",
`version` (currently 1), `size`, a checksum, `last_time` (RTC seconds), age in minutes,
needs 0..1000, coins, species/colour/outfit/extra, owned-item bit masks, food counts,
flags, school window, name. A file with a wrong magic, version, size or checksum is
ignored and a new game starts. Saved on Sleep/Off, every 2 minutes, on SYS_POWEROFF and
battery events, and before USB (default_event_handler_ex with a save callback).

## Art
`tools/gen_art.py` draws all sprites (32x32, 4 bits per pixel, palette swapped per
species/colour; outfits and extras are separate layers with per-animal anchor points)
and converts `tools/assets/logo-128.png` for the title screen. Output: `art.c`, `art.h`.
Regenerate: `python3 -I tools/gen_art.py` (needs Pillow for the logo).

## Not a plugin any more
On the YP3 plugins and codecs share one arena, so a running plugin stops music. With
`-DWOODLAND_SHELL` the game is compiled into the core (apps/SOURCES lists these files,
`woodland_main()` is called from root_menu.c, `plugin_get_api()` gives it the `rb->` table).
Core-only build: `make -j6 EXTRA_DEFINES="-DYP3_RECOVERY_WATCHDOG -DWOODLAND_SHELL" $PWD/rockbox.elf`.

## Arcade (More > Arcade) and custom looks
Games in `/.rockbox/rocks/games/fwf/`: fwf_burrow, fwf_breaker, fwf_tumble, fwf_studio (.rock); only those
present are listed. Before launch the pet is saved, music stops, and `/.rockbox/woodland/pet.raw`
(32x32 RGB565 LE, 0xF81F clear) + `pet.txt` are written. Afterwards `result.txt`
(`coins=N`, `happy=N`; coins 0..500, happy 0..30 points of the 0..100 bar) is applied and deleted.
Pixel Studio designs `designs/d0.raw..d7.raw` (same format) appear as Look: My design 1..8 in
customise and the wardrobe; a design replaces the body (no face overlay), wearables stay on top.

## Build (old plugin form, host preview only)
    ln -sfn "$PWD" /tmp/wg-src   # from the top of this source tree
    mkdir -p build-game && cd build-game
    /tmp/wg-src/tools/configure --no-ccache --target=yp3 --ram=1 --rbdir=/.rockbox --type=N \
        --compiler-prefix=<toolchain>/bin/arm-none-eabi-
    make -j6 $PWD/apps/plugins/woodland/woodland.rock
Install as `/.rockbox/rocks/games/woodland.rock`.

## Host preview (no SDL needed)
`tools/host_sim/` builds the plugin against a stand-in `plugin.h` that draws into a
128x160 buffer and replays a key script, writing PPM screenshots:
    sh tools/host_sim/build.sh /tmp/wg-sim
    WG_FONT=<tree>/fonts/08-Rockfont.bdf /tmp/wg-sim script.txt OUTDIR SAVEROOT
Script lines: `K tick OK|UP|DOWN|LEFT|RIGHT|BACK|MENU`, `H tick L|R|N` (held), `S tick name` (snapshot).
`WG_NOW=<unix secs>` sets the fake clock (use it to test offline catch-up).

## Round 4: badges, bigger shop, flags, Tools hooks

- Shop: 8 categories (Food, Outfits, Head, Neck, Face, Held, Flags, Room), 37 items + 5 buyable foods + 12 free pride flags. Everything is listed; locked rows show a padlock and a short condition, the full condition is shown above the list.
- Badges: 23 achievements (More > Badges, progress like 12/50). A toast shows "Badge earned: ... New item in the shop!". Counters live in the v4 save (v1-v3 saves migrate; badges the pet already earns are granted silently, owned items stay owned).
- Room items (Hang, Floor slots) are drawn behind the pet on the main screen.
- Flags (Held slot, free): Rainbow, Progress, Trans, Bi, Lesbian, Pansexual, Non-binary, Asexual, Aromantic, Genderfluid, Agender, Intersex; 2-frame wave.
- result.txt keys the arcade games may write (unknown keys ignored): `coins` (0..500), `happy` (0..30), `game` (burrow|breaker|tumble|studio), `level` (burrow level), `score` (tumble score), `lines` (leaf lines cleared this run), `designs` (designs saved).
- Tools hooks: `woodland_tools_menu/tick/keep_awake` (apps/woodland_tools). tools_stub.c has weak stubs for the host preview only; it is not in apps/SOURCES.
- Host preview: tools/host_sim/cheat.c (env WG_CHEAT) patches the loaded pet for screenshots.

## Round 5: many pets and the Woodland Isle

- Up to 8 pets (More > Pets): own name, look, wearables, needs and age; the active pet is the one on screen, the others age and tire at half speed. Coins, shop stock, owned items and badges are shared. Counters for badges are shared too. Raising a pet to adult brings a new egg. Save v5 (v1-v4 migrate; the old pet becomes pet 1).
- Explore (main bar) launches the separate plugin apps/plugins/fwf_isle (not in the core, to save flash). It generates a new island each trip and needs no files. Island wearables are shared in island_items.h; the Collection book (More) lists them.
- pet.txt now has: name, species, species_id, energy (0..100), pet (active slot), pets (count), owned (island item ids).
- result.txt from the isle: coins, happy, game=isle, energy=-N, biome_likes=N, found=id,id, egg=<species>.
