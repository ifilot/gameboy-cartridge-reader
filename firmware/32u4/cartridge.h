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
void cartridge_flash_erase(uint16_t address);
void cartridge_flash_reset(void);

#endif
