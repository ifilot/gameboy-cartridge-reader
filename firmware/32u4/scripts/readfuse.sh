#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
# Read-only; use AVRDUDE and PROGRAMMER to select installed tools/hardware.
exec "${AVRDUDE:-avrdude}" -c "${PROGRAMMER:-usbasp}" -p m32u4 \
    -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h -U lock:r:-:h
