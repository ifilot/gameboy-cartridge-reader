/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GBCR_USB_SERIAL_H
#define GBCR_USB_SERIAL_H

#include <stdbool.h>
#include <stdint.h>

void usb_serial_init(void);
void usb_serial_task(void);
bool usb_serial_connected(void);
uint8_t usb_serial_session(void);
/* Nonblocking: -1 means no byte; false means retry this packet later.
 * Packets have 0..64 bytes; zero terminates an exact-multiple bulk transfer.
 * No caller may busy-wait on these functions. */
int16_t usb_serial_read(void);
bool usb_serial_send(const uint8_t *data, uint8_t length);
/* Leave the bus (before a reset into the bootloader). */
void usb_serial_detach(void);

#endif
