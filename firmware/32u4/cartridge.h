/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GBCR_CARTRIDGE_H
#define GBCR_CARTRIDGE_H

#include <stdbool.h>
#include <stdint.h>

void cartridge_init(void);
/* Release all strobes and deselect RAM/flash, including after an aborted transfer. */
void cartridge_idle(void);
uint8_t cartridge_read(uint16_t address);
void cartridge_write(uint16_t address, uint8_t value);
void cartridge_ram_enable(bool enabled);
void cartridge_flash_id(uint8_t id[2]);
void cartridge_flash_program(uint16_t address, uint8_t value);
/* Program with the mapper's ROM bank register (0x2000) at 1 for the command
 * cycles and at `bank` for the data cycle. On an MBC1-style flash cartridge
 * whose flash A14 follows bank bit 0 in 0x4000-0x7FFF, 0x5555 then reaches
 * the flash with A14 = 1 for every target bank. The bank register is left
 * at `bank`, so the target address can be polled afterwards. */
void cartridge_flash_program_banked(uint16_t address, uint8_t value, uint8_t bank);
void cartridge_flash_erase(uint16_t address);
void cartridge_flash_reset(void);

#endif
