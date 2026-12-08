#!/bin/sh
# Build MINEBOY. Needs GBDK-2020 (set GBDK_HOME) and python3.
set -e
GBDK_HOME=${GBDK_HOME:-/home/claude/tools/gbdk}
python3 gen_gfx.py
"$GBDK_HOME/bin/lcc" -Wm-yc -Wm-yt0x1B -Wm-yo4 -Wm-ya4 -Wm-yn"MINEBOY" -Wl-m -Wl-j -o mineboy.gbc main.c gfx.c
ls -l mineboy.gbc
