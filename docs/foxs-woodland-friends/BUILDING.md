# Building Fox's Woodland Friends

This is only needed to change the game. To install it, use a
[release](../../../../releases/latest).

The build is the YP3 port's own `tools/yp3/release.sh` with one switch,
`-DWOODLAND_SHELL`. That switch boots straight into the game, hides the Rockbox
menus, splash and USB screens, and links the pet game and the Tools suite into
the firmware.

## Needs

Linux x86-64 (Debian or Ubuntu tested) with:

```sh
sudo apt-get install -y build-essential perl python3 git curl ca-certificates bzip2 xz-utils zip
```

`release.sh` downloads the pinned Arm toolchain (`gcc-arm-none-eabi-10.3-2021.10`,
checked by sha256) into the cache folder by itself.

You also need the rockslop source, for its package maker:

```sh
git clone https://github.com/jaydens-tasty-slop/rockslop
```

## Build

From the top of this repository, on the `foxs-woodland-friends` branch:

```sh
RELEASE_DEFINES=-DWOODLAND_SHELL \
MKPKG=../rockslop/packaging/mkpkg.py \
YP3_ASSETS=https://github.com/jaydens-tasty-slop/rockbox/releases/download/yp3-assets-3/yp3-assets-3.tar.xz \
YP3_ASSETS_SHA256=754769b1e55ab2464cfb5ac922581f63dc90a964a6338b7b17585fefb325723d \
YP3_CACHE=$HOME/.cache/yp3 \
sh tools/yp3/release.sh fwf-dev ../out
```

That makes `../out/rockbox-yp3-fwf-dev.tar.xz`, a rockslop package. It takes about
10 minutes the first time.

Without `RELEASE_DEFINES` you get the normal Rockbox build. The arcade plugins are
still built, but the pet game and Tools are not linked in.

## Adding the preloaded music

The release package also carries the `Music` folder. Put a copy of `../out/card`
somewhere, add a `Music` folder beside its `.rockbox`, and package it again from
the build folder (the Arm toolchain must be on `PATH`, for `objdump`):

```sh
cd ../out/build
PATH=$HOME/.cache/yp3/toolchain/gcc-arm-none-eabi-10.3-2021.10/bin:$PATH \
python3 ../../rockslop/packaging/mkpkg.py yp3 \
  --placer ../../rockbox/tools/yp3/package.py --elf rockbox.elf \
  --codecs lib/rbcodec/codecs/xip/codecs.flash --card /path/to/card-copy \
  --version fwf-dev --title "Fox's Woodland Friends for the YP3" \
  --boards yp3,yp3-s,yp3-a,yp3-v -o ../foxs-woodland-friends-dev.tar.xz
```

(Adjust the `../../rockslop` and `../../rockbox` paths to where your clones are.)
rockslop copies everything in the card folder to the root of the player's card.

## Installing your build

```sh
sudo rockslop-cli flash ../out/rockbox-yp3-fwf-dev.tar.xz
```

## Previewing on a PC

Each game has a `host_sim/` folder: a small harness that runs the game on Linux
against a scripted list of key presses and saves screenshots (PPM). For the pet game:

```sh
sh apps/plugins/woodland/tools/host_sim/build.sh /tmp/wg-sim
WG_FONT=fonts/08-Rockfont.bdf /tmp/wg-sim script.txt outdir rootdir
```

A script line is `K <ms> <KEY>` (a key press), `H <ms> <keys>` (held keys) or
`S <ms> <name>` (screenshot). `rootdir` stands in for the card.
`WG_BATT=<0-100>` and `WG_CHG=1` fake the battery.

## Where things are

| path | what |
|---|---|
| `apps/plugins/woodland/` | the pet game: `main.c` screens, `pet.c` rules and items, `gfx.c` drawing, `art.c` generated art (`tools/gen_art.py`), `arcade.c` game launcher, `music.c` |
| `apps/woodland_tools/` | alarm, reminders, stopwatch, countdown, calculator, notepad |
| `apps/plugins/fwf_*/` | arcade games, Pixel Studio (`fwf_studio`) and Woodland Isle (`fwf_isle`), each a `.rock` in `/.rockbox/rocks/games/fwf/` |
| `apps/root_menu.c`, `apps/main.c`, `firmware/export/config/yp3.h` | the `WOODLAND_SHELL` boot changes |
| `apps/bitmaps/native/*.woodland.*` | splash and USB screens |

### Why the pet game is inside the firmware

On the YP3, plugins and audio codecs share one 128 KB buffer. A plugin running
means no music. So the pet game is linked into the core, and music plays under it.
The arcade games are plugins, so music pauses while one runs and resumes after.
The core has about 35 KB of flash left: large new features should be plugins.

### The game ↔ plugin hand-over

Before an arcade game or the island starts, the core writes
`/.rockbox/woodland/pet.raw` (32x32 RGB565 little-endian, `0xF81F` transparent)
and `pet.txt` (`key=value` lines). When the plugin ends, it writes `result.txt`
(`coins`, `happy`, `game`, `level`, `score`, `lines`, `designs`, `found`, `egg`,
`energy`, `biome_likes`). The core reads it back and deletes it.

**A new arcade game must be added to the `games[]` list in `arcade.c`** as well as
`apps/plugins/SUBDIRS` and `CATEGORIES`.
