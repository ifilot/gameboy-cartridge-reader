/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Diagnostic backend: the USB-only image never changes cartridge GPIO. */
#include "cartridge.h"

void cartridge_init(void) {}
void cartridge_idle(void) {}
uint8_t cartridge_read(uint16_t address) { (void)address; return 0xff; }
void cartridge_write(uint16_t address, uint8_t value) { (void)address; (void)value; }
void cartridge_ram_enable(bool enabled) { (void)enabled; }
void cartridge_flash_id(uint8_t id[2]) { id[0] = id[1] = 0xff; }
void cartridge_flash_program(uint16_t address, uint8_t value) { (void)address; (void)value; }
void cartridge_flash_program_banked(uint16_t address, uint8_t value, uint8_t bank)
{
    (void)address; (void)value; (void)bank;
}
void cartridge_flash_erase(uint16_t address) { (void)address; }
void cartridge_flash_reset(void) {}
