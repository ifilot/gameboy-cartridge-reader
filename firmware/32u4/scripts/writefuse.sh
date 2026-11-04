#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
# Explicitly select the reset destination; never silently assume a bootloader.
case "${1:-}" in
    standalone) high_fuse=0xD9 ;;
    bootloader) high_fuse=0xD8 ;;
    *) echo "Usage: $0 standalone|bootloader (see ../README.md before writing fuses)" >&2; exit 2 ;;
esac
exec "${AVRDUDE:-avrdude}" -c "${PROGRAMMER:-usbasp}" -p m32u4 \
    -U lfuse:w:0xFF:m -U "hfuse:w:${high_fuse}:m" -U efuse:w:0xCB:m
