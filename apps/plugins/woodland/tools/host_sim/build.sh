#!/bin/sh
# Build the host harness: sh build.sh OUTBINARY
cd "$(dirname "$0")" && gcc -O1 -Wall -Wextra -Wno-pointer-sign -I. -I../.. -o "${1:-/tmp/wg-sim}" \
  sim.c ../../main.c ../../pet.c ../../gfx.c ../../minigame.c ../../music.c ../../arcade.c ../../art.c ../../tools_stub.c cheat.c
