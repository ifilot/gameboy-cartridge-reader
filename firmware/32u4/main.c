/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <avr/interrupt.h>
#include <avr/power.h>
#include <avr/wdt.h>
#include <util/atomic.h>

#include "cartridge.h"
#include "protocol.h"
#include "usb_serial.h"

static volatile uint16_t milliseconds;

/* The watchdog can survive a watchdog reset with a short timeout. Disable it
 * before C startup clears RAM, then re-enable it after hardware setup. */
void early_startup(void) __attribute__((naked, section(".init3"), used));
void early_startup(void)
{
    MCUSR = 0;
    wdt_disable();
}

ISR(TIMER0_COMPA_vect)
{
    ++milliseconds;
}

int main(void)
{
    cli();
    clock_prescale_set(clock_div_1);
    power_all_enable();
    /* Restore application interrupt vectors if entered from a bootloader. */
    MCUCR = _BV(IVCE);
    MCUCR = 0;
    cartridge_init();
    protocol_reset();

    TCCR0A = _BV(WGM01);
    TCCR0B = _BV(CS01) | _BV(CS00);
    OCR0A = 249; /* 16 MHz / 64 / 250 = 1 kHz. */
    TIMSK0 = _BV(OCIE0A);
    wdt_enable(WDTO_2S);
    usb_serial_init();
    sei();

    uint8_t session = usb_serial_session();
    bool connected = false;
    for (;;) {
        wdt_reset();
        usb_serial_task();
        bool ready = usb_serial_connected();
        uint8_t current_session = usb_serial_session();
        if (current_session != session || connected != ready) {
            protocol_reset();
            session = current_session;
            connected = ready;
        }
        if (ready) {
            uint16_t now;
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { now = milliseconds; }
            protocol_task(now);
        }
    }
}
