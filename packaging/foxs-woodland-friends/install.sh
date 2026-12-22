#!/bin/sh
# Fox's Woodland Friends installer for Linux (x86-64).
# Uses sudo to reach the player over USB. To run without sudo, install rockslop's
# udev rule once, then reconnect the player:
#   sudo cp 70-rockslop.rules /etc/udev/rules.d/ && sudo udevadm control --reload
cd "$(dirname "$0")" || exit 1
PKG=$(ls foxs-woodland-friends-*.tar.xz 2>/dev/null | tail -1)
[ -n "$PKG" ] || { echo "Cannot find foxs-woodland-friends-*.tar.xz next to this script."; exit 1; }
chmod +x rockslop-cli
cat <<TXT

 Fox's Woodland Friends installer
 ================================
 Package: $PKG

 FIRST INSTALL on a new player:
   1. Charge the player.
   2. Switch it OFF: hold the centre button until the screen goes dark.
   3. Hold DOWN on the D-pad while you plug the USB cable in.
      Let go when this window says it has found the player.
      (The player's screen stays dark. That is normal.)
   4. When asked, type  NO BACKSIES  and press Enter.

 UPDATING a player that already has the game: just plug it in switched on.

 Keep the cable in until it says "done: unplug the player".

TXT
printf ' Press Enter to start... '; read _
if [ -f /etc/udev/rules.d/70-rockslop.rules ] || [ "$(id -u)" = 0 ]; then RUN=; else RUN=sudo; fi
$RUN ./rockslop-cli flash "$PKG" --wait 600
rc=$?
echo
if [ $rc = 0 ]; then echo " Finished. Unplug the player and switch it on: hold the centre button."
else echo " Something went wrong (exit $rc). The message above starts with an error number: see ERRORS.md in this folder."; fi
