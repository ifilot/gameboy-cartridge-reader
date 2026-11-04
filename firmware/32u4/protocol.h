/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GBCR_PROTOCOL_H
#define GBCR_PROTOCOL_H

#include <stdint.h>

enum protocol_error {
    PROTOCOL_OK = 0,
    PROTOCOL_BAD_COMMAND = 1,
    PROTOCOL_BAD_ADDRESS = 2,
    PROTOCOL_TRANSFER_TIMEOUT = 3,
    PROTOCOL_FLASH_TIMEOUT = 4,
    PROTOCOL_FLASH_VERIFY = 5,
    PROTOCOL_UNAVAILABLE = 6,
    PROTOCOL_WRONG_CHIP = 7,
    PROTOCOL_SESSION_ABORTED = 8
};

/* Call reset on USB configuration/reset/disconnect/suspend boundaries. */
void protocol_reset(void);
/* One bounded step; timestamps wrap naturally every 65536 ms. */
void protocol_task(uint16_t now_ms);

#endif
