/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cartridge.h"

#include <avr/io.h>
#include <util/atomic.h>
#include <util/delay.h>

#define RD _BV(PB5)
#define WR _BV(PB6)
#define RAM_CS _BV(PE6)
#define LATCH_LOW _BV(PF0)
#define LATCH_HIGH _BV(PF1)
#define FLASH_WE _BV(PF6)
#define CART_RESET _BV(PF7)
#define BANK_REGISTER 0x2000 /* MBC1/MBC5 ROM bank select */

static void data_input(void)
{
    DDRD = 0;
    PORTD = 0;
}

/* The two 74HC273 address latches share PORTD with the cartridge data bus.
 * Call only with /RD, /WR and AUDIO (/WE on the flash cartridge) inactive. */
static void address_set(uint16_t address)
{
    PORTD = (uint8_t)(address >> 8);
    DDRD = 0xff;
    PORTF |= LATCH_HIGH;
    _delay_us(0.25);
    PORTF &= (uint8_t)~LATCH_HIGH;
    PORTD = (uint8_t)address;
    PORTF |= LATCH_LOW;
    _delay_us(0.25);
    PORTF &= (uint8_t)~LATCH_LOW;
    data_input();
}

void cartridge_idle(void)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        PORTB |= RD | WR;
        PORTE |= RAM_CS;
        PORTF |= FLASH_WE | CART_RESET;
        address_set(0x8000); /* A15 is /CE on the writable 32 KiB cartridge. */
    }
}

void cartridge_init(void)
{
    /* PF6/PF7 are JTAG pins. Two consecutive writes disable JTAG even when
     * the JTAGEN fuse is programmed; leave ISP pins PB1..PB3 as inputs. */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        uint8_t control = MCUCR | _BV(JTD);
        MCUCR = control;
        MCUCR = control;
        PORTB |= RD | WR;
        DDRB |= RD | WR;
        PORTE |= RAM_CS;
        DDRE |= RAM_CS;
        PORTF = (PORTF & (uint8_t)~(LATCH_LOW | LATCH_HIGH)) | FLASH_WE | CART_RESET;
        DDRF |= LATCH_LOW | LATCH_HIGH | FLASH_WE | CART_RESET;
        data_input();
    }
    cartridge_idle();
}

uint8_t cartridge_read(uint16_t address)
{
    uint8_t value;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        address_set(address);
        PORTB &= (uint8_t)~RD;
        _delay_us(0.5);
        value = PIND;
        PORTB |= RD;
    }
    return value;
}

void cartridge_write(uint16_t address, uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        address_set(address);
        PORTD = value;
        DDRD = 0xff;
        _delay_us(0.25);
        PORTB &= (uint8_t)~WR;
        _delay_us(0.5);
        PORTB |= WR;
        _delay_us(0.25);
        data_input();
    }
}

void cartridge_ram_enable(bool enabled)
{
    cartridge_write(0, enabled ? 0x0a : 0);
    if (enabled)
        PORTE &= (uint8_t)~RAM_CS;
    else
        PORTE |= RAM_CS;
}

static void flash_command(uint16_t address, uint8_t value)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        address_set(address & 0x7fff);
        PORTD = value;
        DDRD = 0xff;
        _delay_us(0.25);
        PORTF &= (uint8_t)~FLASH_WE;
        _delay_us(0.5);
        PORTF |= FLASH_WE;
        _delay_us(0.25);
        /* Release the data bus before clocking either address latch. */
        data_input();
        address_set(0x8000);
    }
}

static void flash_unlock(void)
{
    flash_command(0x5555, 0xaa);
    flash_command(0x2aaa, 0x55);
}

void cartridge_flash_reset(void)
{
    flash_command(0x5555, 0xf0);
    cartridge_idle();
}

void cartridge_flash_id(uint8_t id[2])
{
    cartridge_idle(); /* RAM must not drive the bus during flash ID reads. */
    flash_unlock();
    flash_command(0x5555, 0x90);
    _delay_us(1);
    id[0] = cartridge_read(0);
    id[1] = cartridge_read(1);
    cartridge_flash_reset();
}

void cartridge_flash_program(uint16_t address, uint8_t value)
{
    flash_unlock();
    flash_command(0x5555, 0xa0);
    flash_command(address, value);
}

void cartridge_flash_program_banked(uint16_t address, uint8_t value, uint8_t bank)
{
    /* Writes to the bank register use /WR; the flash only sees AUDIO (/WE). */
    cartridge_write(BANK_REGISTER, 1);
    flash_unlock();
    flash_command(0x5555, 0xa0);
    cartridge_write(BANK_REGISTER, bank);
    flash_command(address, value);
}

void cartridge_flash_erase(uint16_t address)
{
    flash_unlock();
    flash_command(0x5555, 0x80);
    flash_unlock();
    flash_command(address, 0x30);
}
