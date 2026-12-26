# Fox's Woodland Friends

A cosy virtual-pet game that turns a cheap **Smartlink SL6801 "YP3"** MP3 player
into a pocket pet. You raise up to 8 woodland animals, explore an island that
changes on every trip, play 10 arcade mini-games, and listen to your own music,
all on a 128x160 screen with five buttons.

![Fox's Woodland Friends screenshots](docs/foxs-woodland-friends/screenshots.png)

It replaces the player's own software. Switch it on and the game starts. There are
no other menus to get lost in.

- **[Download the latest release](../../releases/latest)**: one zip for Windows, one
  archive for Linux.
- **Android (early test):** [v0.5.2-android1](../../releases/tag/v0.5.2-android1), an `.apk` of the
  same game for phones. No music yet. Source in [android-port](android-port/README.md).
- **[How to install](#install)**: about 10 minutes, mostly waiting.
- **[How to play](docs/foxs-woodland-friends/PLAYING.md)**
- **[Going back to the original software](#going-back-to-the-original-software)**
- **[Building it yourself](docs/foxs-woodland-friends/BUILDING.md)**

## What's in it

- **Pets.** 10 animals (fox, hedgehog, owl, rabbit, deer, squirrel, badger, frog,
  bear cub, mouse). Each has its own colours, eyes, markings and tail. Up to 8 pets
  at once. They get hungry, tired, grubby and bored in real time, also while the
  player is off. Nothing ever dies: a neglected pet just looks sad.
- **Dressing up.** Hats, glasses, scarves, held items and pride flags. A shop
  where some items unlock only with badges. Room decorations.
- **Woodland Isle.** Walk your pet around a made-up island: forest, meadow,
  water, beach, hills and caves. Each animal has a favourite place. Rare
  wearables are hidden in the ground, and the island is different every trip.
- **Arcade.** 9 original arcade games: Berry Burrow, Leaf Breaker, Leaf Tumble,
  Caterpillar Patch, Stump Hop, Pond Hop, Firefly Jar, Dandelion Drift and
  Tunnel Trouble. There's also **Pixel Studio** to draw your own character, and
  Acorn Catch behind the Play button. The games earn coins for the shop.
- **Music.** Play your own songs from the player. 30 free instrumental tracks
  come preloaded (game-style, pop and K-pop-style, all CC0 or CC BY).
- **Tools.** Alarm clock, reminders (for example medication), stopwatch,
  countdown, calculator and notepad.
- **Battery icon** on the main screen, with a "charge me" warning when low.

## Will it work on my player?

It works on the **Smartlink SL6801 "YP3"** family only. These are sold on
AliExpress and elsewhere under many names, often as a "YP3" or with no name at all.
Lookalike players with another chip inside **will not work**. The installer
checks the chip and refuses players it doesn't know, so trying it is safe.

Check before you buy or install:

| check | what you should see |
|---|---|
| Screen | small colour screen, 128x160 |
| Buttons | a D-pad (up, down, left, right) with a centre button |
| Its own settings, on the version / about screen | firmware version starting `yp3_` (for example `yp3_2.0.43`) |
| Plugged into a computer (Windows Device Manager or Linux `lsusb`) | USB ID `301a:2801` ("SMTLINK CARDREADER") |

**Tested on:** the YP3 with D-pad and centre button, firmware `yp3_2.0.43`. The YP3-S,
YP3-A and YP3-V should work (the installer offers them), but the game has not
been tried on them.

You also need a **microSD card in the player**, formatted FAT32 (not exFAT).
Cards of 32 GB and under are usually FAT32 already. See
[Format a card FAT32](https://github.com/jaydens-tasty-slop/rockslop#format-a-card-fat32)
if yours isn't.

## Install

The installer is [rockslop](https://github.com/jaydens-tasty-slop/rockslop), a free
open-source flasher for these players. It's included in the download.

**Before you start, read this.** This writes new software into the player's
memory. It has worked well on our player, but it's unofficial: **it can break
your player, and it ends the warranty**. The first time, rockslop asks you to
agree to that by typing `NO BACKSIES`. **Don't return a flashed player to the
seller.** rockslop backs up the player's original software before it writes
anything, so you can always go back (see below).

Charge the player first. The installer refuses a flat battery.

### Windows

1. Download `FoxsWoodlandFriends-windows.zip` from the
   [releases page](../../releases/latest).
2. Right-click it > **Extract All**. Open the folder it makes.
3. Double-click **`Install.bat`**.
   - If Windows says "Windows protected your PC": click **More info** >
     **Run anyway**. The program isn't code-signed, which is why you see this.
4. Follow the steps in the black window. The first time:
   1. Switch the player off: hold the centre button until the screen goes dark.
   2. Hold **Down** on the D-pad while you plug the USB cable in. Let go once the
      window says it has found the player. The player's screen stays dark in this mode.
   3. Type `NO BACKSIES` when asked, then press Enter.
5. Wait. It backs up the player, writes the game, restarts the player and copies
   the files onto the card. Keep the cable in until it says **done: unplug the player**.

No driver is needed on Windows 10 or 11.

### Linux (x86-64)

1. Download `FoxsWoodlandFriends-linux.tar.gz` from the
   [releases page](../../releases/latest).
2. Open a terminal there and unpack and run it:
   ```sh
   tar xzf FoxsWoodlandFriends-linux.tar.gz
   cd FoxsWoodlandFriends
   ./install.sh
   ```
   It asks for your password (sudo) to reach the player over USB. To avoid that,
   install rockslop's udev rule first (see `install.sh`).
3. Do steps 4 and 5 of the Windows section.

### After installing

Unplug the player and switch it on (hold the centre button). Choose a friend, give
it a name, and you're away. To add music, plug the player in while it's on. It
shows up as a USB drive with a **Music** folder: copy songs in there.

Leave the `.rockbox` folder alone. It holds the game and your save.

### Updating to a newer version

Run the installer from the new release the same way. The player can stay
switched on (no need to hold Down), and the pets and save are kept.

## Going back to the original software

rockslop kept a backup of the player's original software, both on your computer
and on the player's card (`.rockbox/yp3-...-stock.bin`). To put it back:

- **Windows:** open a Command Prompt in the folder and run
  `rockslop-cli.exe restore yp3`
- **Linux:** `sudo ./rockslop-cli restore yp3`

Then follow the steps it prints. See rockslop's
[Backups](https://github.com/jaydens-tasty-slop/rockslop#backups) section for
the details.

## Problems

| problem | what to do |
|---|---|
| The window never finds the player | Use a different USB cable (some only charge) or port. For the first install, the player must be off and **Down** held while plugging in. |
| `E270: battery too low` | Charge the player for an hour, then try again. |
| `E511` (exFAT card) | Format the card FAT32 (link above). |
| An error with a number | Look it up in rockslop's [ERRORS.md](https://github.com/jaydens-tasty-slop/rockslop/blob/master/ERRORS.md). |
| The firmware went on but the card step failed | Run `Install.bat` / `install.sh` again with the player switched on. It only redoes what's missing. |
| The player won't switch on after a failed install | Hold Down and plug it in: its download mode is in the chip's ROM and can't be overwritten. Then install again. |
| Something in the game is wrong | [Open an issue](../../issues) on this repository. |

## Where the source is

This repository is a fork of
[jaydens-tasty-slop/rockbox](https://github.com/jaydens-tasty-slop/rockbox), the
rockslop Rockbox port for these players. The game lives in:

- `apps/plugins/woodland/`: the pet game (built into the firmware, so music keeps
  playing while you play)
- `apps/woodland_tools/`: alarm, reminders, stopwatch, countdown, calculator,
  notepad
- `apps/plugins/fwf_*/`: the arcade games, Pixel Studio and Woodland Isle
- `firmware/export/config/yp3.h`, `apps/main.c`, `apps/root_menu.c`: the
  `WOODLAND_SHELL` switch, which boots straight into the game

[BUILDING.md](docs/foxs-woodland-friends/BUILDING.md) explains how to build it.

## Credits and licences

- **Rockbox**: [rockbox.org](https://www.rockbox.org), GPL-2.0-or-later. YP3 port and the
  rockslop flasher by [jaydens-tasty-slop](https://github.com/jaydens-tasty-slop), also
  GPL-2.0-or-later.
- **Fox's Woodland Friends** (the game, the art and the arcade games): GPL-2.0-or-later, the same as
  the rest of the tree. All characters, art and games are original.
- **Logo font**: [Fredoka](https://fonts.google.com/specimen/Fredoka), SIL Open Font
  Licence 1.1.
- **Preloaded music**: 30 tracks under CC0 1.0 or CC BY 4.0, by Superrichmimi,
  HoliznaCC0, Kevin MacLeod (incompetech.com), Shane Ivers, 1000 Handz, Elijah_K,
  JMHBM and Partee Citee. Full credits with sources are in `Music/CREDITS.txt` on the
  player and in [MUSIC-CREDITS.txt](docs/foxs-woodland-friends/MUSIC-CREDITS.txt).

This project has no connection with the makers or sellers of these players.
