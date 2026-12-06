/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "protocol.h"
#include "cartridge.h"
#include "usb_serial.h"

#include <stdbool.h>
#include <string.h>

#ifndef GBCR_USB_ONLY
#define GBCR_USB_ONLY 0
#endif

#define TRANSFER_TIMEOUT_MS 2000u
#define PROGRAM_TIMEOUT_MS 10u
#define ERASE_TIMEOUT_MS 100u
#define BANK_REGISTER 0x2000u

enum phase { COMMAND, ECHO, REPLY, READ, READ_END, PAYLOAD, PROGRAM_START, PROGRAM_WAIT,
             ERASE_WAIT, ERASE_VERIFY, LOCKED };
enum operation { NONE, INFO, TIME, STATUS, HEADER, BLOCK, WRITE, RAM_ON, RAM_OFF,
                 RAM_WRITE, FLASH_ID, FLASH_WRITE, FLASH_WRITE_BANKED, FLASH_ERASE, DISCARD,
                 BOOTLOADER };

static enum phase phase;
static enum operation operation;
static uint8_t command[8], command_used;
static uint8_t packet[64], packet_length;
static uint8_t payload[256];
static uint16_t address, remaining, received, progress_ms, flash_started_ms, polls;
static uint8_t value, bank, last_error;
static bool flash_active, bootloader_requested;

static const char board_info[16] = "GBCR-AVR-V3.2.0";
static const char build_date[16] = __DATE__;
static const char build_time[16] = __TIME__;

static void fail(uint8_t error, bool isolate_payload)
{
    last_error = error;
    if (flash_active)
        cartridge_flash_reset();
    flash_active = false;
    cartridge_idle();
    phase = isolate_payload ? LOCKED : COMMAND;
    command_used = packet_length = 0;
}

void protocol_reset(void)
{
    if ((phase != COMMAND && phase != LOCKED) || command_used)
        last_error = PROTOCOL_SESSION_ABORTED;
    if (flash_active)
        cartridge_flash_reset();
    flash_active = false;
    cartridge_idle();
    phase = COMMAND;
    operation = NONE;
    command_used = packet_length = 0;
    /* Keep the last failure available to STATUS00 across a session reset. */
}

static bool matches(const char *text)
{
    return memcmp(command, text, 8) == 0;
}

static bool hex_number(uint8_t offset, uint8_t length, uint16_t *result)
{
    uint16_t number = 0;
    for (uint8_t i = 0; i < length; ++i) {
        uint8_t c = command[offset + i], digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else return false;
        number = (uint16_t)((number << 4) | digit);
    }
    *result = number;
    return true;
}

static void decode(void)
{
    uint16_t argument = 0;
    operation = NONE;
    remaining = received = 0;
    if (matches("READINFO")) operation = INFO;
    else if (matches("COMPTIME")) operation = TIME;
    else if (matches("STATUS00")) operation = STATUS;
    else if (matches("READHDR0")) operation = HEADER;
    else if (matches("DEVIDSST")) operation = FLASH_ID;
    else if (matches("BOOTLOAD")) operation = BOOTLOADER;
    else if (matches("RAMON000")) operation = RAM_ON;
    else if (matches("RAMOFF00")) operation = RAM_OFF;
    else if (matches("RMWR2k00") || matches("RMWR4kA0") || matches("RMWR4kB0")) {
        operation = RAM_WRITE;
        address = matches("RMWR4kB0") ? 0xb000 : 0xa000;
        remaining = matches("RMWR2k00") ? 2048 : 4096;
    } else if (!memcmp(command, "WRST", 4)) {
        remaining = 256;
        if (!hex_number(4, 4, &address)) last_error = PROTOCOL_BAD_COMMAND;
        else if ((address & 0xff) || address > 0x7f00) last_error = PROTOCOL_BAD_ADDRESS;
        else operation = FLASH_WRITE;
        if (operation == NONE) operation = DISCARD;
    } else if (!memcmp(command, "WB", 2)) {
        remaining = 256;
        if (!hex_number(2, 4, &address) || !hex_number(6, 2, &argument))
            last_error = PROTOCOL_BAD_COMMAND;
        else if ((address & 0xff) || address > 0x7f00) last_error = PROTOCOL_BAD_ADDRESS;
        else {
            operation = FLASH_WRITE_BANKED;
            bank = (uint8_t)argument;
        }
        if (operation == NONE) operation = DISCARD;
    } else if (!memcmp(command, "RDBK", 4) || !memcmp(command, "ESST", 4)) {
        if (!hex_number(4, 4, &address)) last_error = PROTOCOL_BAD_COMMAND;
        else if ((address & 0xfff) || (command[0] == 'E' && address > 0x7000))
            last_error = PROTOCOL_BAD_ADDRESS;
        else operation = command[0] == 'E' ? FLASH_ERASE : BLOCK;
    } else if (!memcmp(command, "WR", 2)) {
        if (hex_number(2, 4, &address) && hex_number(6, 2, &argument)) {
            operation = WRITE;
            value = (uint8_t)argument;
        } else last_error = PROTOCOL_BAD_COMMAND;
    } else last_error = PROTOCOL_BAD_COMMAND;

    if (GBCR_USB_ONLY && operation != NONE && operation != INFO && operation != TIME && operation != STATUS &&
        operation != BOOTLOADER) {
        last_error = PROTOCOL_UNAVAILABLE;
        operation = remaining ? DISCARD : NONE;
    }
}

static bool supported_flash(void)
{
    uint8_t id[2];
    cartridge_flash_id(id);
    if (id[0] == 0xbf && (id[1] == 0xb5 || id[1] == 0xb6 || id[1] == 0xb7))
        return true;
    last_error = PROTOCOL_WRONG_CHIP;
    return false;
}

static bool flash_write(void)
{
    return operation == FLASH_WRITE || operation == FLASH_WRITE_BANKED;
}

static void program(uint16_t at, uint8_t data)
{
    if (operation == FLASH_WRITE_BANKED) cartridge_flash_program_banked(at, data, bank);
    else cartridge_flash_program(at, data);
}

static void erase_reply(bool success)
{
    if (success) {
        flash_active = false;
        cartridge_idle();
    }
    packet[0] = success ? (uint8_t)(polls >> 8) : 0xff;
    packet[1] = success ? (uint8_t)polls : 0xff;
    packet_length = 2;
    phase = REPLY;
}

static void start_operation(uint16_t now)
{
    packet_length = 0;
    switch (operation) {
    case INFO:
        memcpy(packet, board_info, sizeof(board_info));
        packet_length = sizeof(board_info);
        phase = REPLY;
        break;
    case TIME:
        memcpy(packet, build_date, 16);
        memcpy(packet + 16, build_time, 16);
        packet_length = 32;
        phase = REPLY;
        break;
    case STATUS:
        packet[0] = last_error;
        packet[1] = GBCR_USB_ONLY;
        packet_length = 2;
        phase = REPLY;
        break;
    case HEADER:
    case BLOCK:
        if (operation == HEADER) address = 0;
        remaining = operation == HEADER ? 0x150 : 0x1000;
        phase = READ;
        break;
    case WRITE:
        cartridge_write(address, value);
        phase = COMMAND;
        break;
    case RAM_ON:
    case RAM_OFF:
        cartridge_ram_enable(operation == RAM_ON);
        phase = COMMAND;
        break;
    case RAM_WRITE:
    case FLASH_WRITE:
    case DISCARD:
        if (operation == FLASH_WRITE && !supported_flash()) operation = DISCARD;
        phase = PAYLOAD;
        break;
    case FLASH_WRITE_BANKED:
        /* The ID command also needs an odd bank; the preflight reads the target. */
        cartridge_write(BANK_REGISTER, 1);
        if (supported_flash()) cartridge_write(BANK_REGISTER, bank);
        else operation = DISCARD;
        phase = PAYLOAD;
        break;
    case BOOTLOADER:
        /* The echo has been sent: main() restarts into the bootloader. Nothing
         * that follows may become a cartridge command. */
        bootloader_requested = true;
        phase = LOCKED;
        break;
    case FLASH_ID:
        cartridge_flash_id(packet);
        packet_length = 2;
        phase = REPLY;
        break;
    case FLASH_ERASE:
        if (!supported_flash()) {
            erase_reply(false);
            break;
        }
        cartridge_flash_erase(address);
        flash_active = true;
        flash_started_ms = now;
        polls = 0;
        phase = ERASE_WAIT;
        break;
    default:
        phase = COMMAND;
        break;
    }
}

void protocol_task(uint16_t now)
{
    if (phase == LOCKED) {
        /* A timed-out binary payload must never become cartridge commands.
         * Only a new USB session (or an explicit DTR drop) unlocks parsing. */
        for (uint8_t i = 0; i < 64 && usb_serial_read() >= 0; ++i) {}
        return;
    }
    if ((phase != COMMAND || command_used) &&
        (uint16_t)(now - progress_ms) >= TRANSFER_TIMEOUT_MS) {
        fail(PROTOCOL_TRANSFER_TIMEOUT, phase != COMMAND);
        return;
    }

    switch (phase) {
    case COMMAND:
        for (uint8_t i = 0; i < 64; ++i) {
            int16_t byte = usb_serial_read();
            if (byte < 0) break;
            if (!command_used && (byte == '\r' || byte == '\n')) continue;
            progress_ms = now;
            command[command_used++] = (uint8_t)byte;
            if (command_used == sizeof(command)) {
                command_used = 0;
                decode();
                phase = ECHO;
                break;
            }
        }
        break;
    case ECHO:
        if (usb_serial_send(command, sizeof(command))) {
            progress_ms = now;
            start_operation(now);
        }
        break;
    case REPLY:
        if (usb_serial_send(packet, packet_length)) {
            if (operation == STATUS) last_error = PROTOCOL_OK;
            phase = COMMAND;
            packet_length = 0;
        }
        break;
    case READ:
        if (!packet_length) {
            packet_length = remaining > sizeof(packet) ? sizeof(packet) : (uint8_t)remaining;
            for (uint8_t i = 0; i < packet_length; ++i)
                packet[i] = cartridge_read((uint16_t)(address + i));
        }
        if (usb_serial_send(packet, packet_length)) {
            bool full_packet = packet_length == sizeof(packet);
            address += packet_length;
            remaining -= packet_length;
            packet_length = 0;
            progress_ms = now;
            if (!remaining) phase = full_packet ? READ_END : COMMAND;
        }
        break;
    case READ_END:
        /* Terminate a 4096-byte response even when the host's bulk read URB
         * requests more data. Without this ZLP usbser can retain the tail. */
        if (usb_serial_send(packet, 0)) phase = COMMAND;
        break;
    case PAYLOAD:
        for (uint8_t i = 0; i < 64; ++i) {
            int16_t byte = usb_serial_read();
            if (byte < 0) break;
            progress_ms = now;
            if (operation == RAM_WRITE) cartridge_write(address++, (uint8_t)byte);
            else if (flash_write()) payload[received++] = (uint8_t)byte;
            if (!--remaining) {
                received = 0;
                phase = flash_write() ? PROGRAM_START : COMMAND;
                break;
            }
        }
        break;
    case PROGRAM_START:
        /* Check the entire block before any programming: flash cannot change
         * zero bits back to one without an erase. Keep USB responsive per byte. */
        if ((cartridge_read((uint16_t)(address + received)) & payload[received]) != payload[received]) {
            fail(PROTOCOL_FLASH_VERIFY, false);
            break;
        }
        if (++received == sizeof(payload)) {
            received = 0;
            program(address, payload[0]);
            flash_active = true;
            flash_started_ms = now;
            phase = PROGRAM_WAIT;
        }
        break;
    case PROGRAM_WAIT: {
        uint16_t current_address = address + received;
        uint8_t sample = cartridge_read(current_address);
        if (((sample ^ payload[received]) & 0x80) == 0 &&
            cartridge_read(current_address) == payload[received]) {
            progress_ms = now;
            if (++received == sizeof(payload)) {
                flash_active = false;
                cartridge_idle();
                phase = COMMAND;
            } else {
                program((uint16_t)(address + received), payload[received]);
                flash_started_ms = now;
            }
        } else if ((uint16_t)(now - flash_started_ms) >= PROGRAM_TIMEOUT_MS) {
            fail(PROTOCOL_FLASH_TIMEOUT, false);
        }
        break;
    }
    case ERASE_WAIT:
        if (polls < 0xfffe) ++polls;
        if ((cartridge_read(address) & 0x80) && cartridge_read(address) == 0xff) {
            received = 0;
            phase = ERASE_VERIFY;
        } else if ((uint16_t)(now - flash_started_ms) >= ERASE_TIMEOUT_MS) {
            fail(PROTOCOL_FLASH_TIMEOUT, false);
            /* Preserve the legacy two-byte response size; FFFF means failure. */
            erase_reply(false);
        }
        break;
    case ERASE_VERIFY:
        for (uint8_t i = 0; i < 64; ++i) {
            if (cartridge_read((uint16_t)(address + received)) != 0xff) {
                fail(PROTOCOL_FLASH_VERIFY, false);
                erase_reply(false);
                break;
            }
            if (++received == 4096) {
                erase_reply(true);
                break;
            }
        }
        progress_ms = now;
        break;
    default:
        break;
    }
}

bool protocol_bootloader_requested(void)
{
    return bootloader_requested;
}
