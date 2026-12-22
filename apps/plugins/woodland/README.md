# Fox's Woodland Friends (woodland.rock)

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

## Build (YP3)
    ln -sfn /home/steven/woodland-pet/src/rockbox-game /tmp/wg-src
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
