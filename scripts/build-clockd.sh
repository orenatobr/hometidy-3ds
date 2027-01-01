#!/bin/sh
# Build out/0004013000F7D402.cxi, the clock service Luma3DS loads from sdmc:/luma/sysmodules/.
# Needs clockd.elf (docker run ... make -f Makefile.clockd) and makerom on PATH. Run from the repository root.
set -eu
mkdir -p out
[ -f clockd.elf ] || { echo "clockd.elf missing: run make -f Makefile.clockd" >&2; exit 1; }
makerom -f ncch -rsf meta/clockd.rsf -elf clockd.elf -o out/0004013000F7D402.cxi
ls -l out/0004013000F7D402.cxi
