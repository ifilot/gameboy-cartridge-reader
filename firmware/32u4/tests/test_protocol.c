/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "protocol.h"
#include "cartridge.h"
#include "usb_serial.h"

#ifndef GBCR_USB_ONLY
#define GBCR_USB_ONLY 0
#endif

static uint8_t input[20000], output[20000], memory[65536];
static size_t input_used, input_read, output_used;
static unsigned writes, programs, erases, resets, reads, banked;
static uint8_t banked_with, bank_at_id;
static unsigned zero_packets;
static bool wrong_chip, incomplete_erase;
static bool send_ready, stuck_program, stuck_erase;
static uint16_t now;

void usb_serial_init(void) {}
void usb_serial_task(void) {}
bool usb_serial_connected(void) { return true; }
uint8_t usb_serial_session(void) { return 0; }
int16_t usb_serial_read(void)
{
    return input_read < input_used ? input[input_read++] : -1;
}
bool usb_serial_send(const uint8_t *data, uint8_t length)
{
    assert(length <= 64);
    if (!send_ready) return false;
    if (!length) ++zero_packets;
    assert(output_used + length <= sizeof(output));
    memcpy(output + output_used, data, length);
    output_used += length;
    return true;
}
void cartridge_init(void) {}
void cartridge_idle(void) {}
uint8_t cartridge_read(uint16_t address) { ++reads; return memory[address]; }
void cartridge_write(uint16_t address, uint8_t value) { ++writes; memory[address] = value; }
void cartridge_ram_enable(bool enabled) { cartridge_write(0, enabled ? 0x0a : 0); }
void cartridge_flash_id(uint8_t id[2])
{
    bank_at_id = memory[0x2000];
    id[0] = wrong_chip ? 0 : 0xbf;
    id[1] = 0xb5;
}
void cartridge_flash_program(uint16_t address, uint8_t value)
{
    ++programs;
    if (!stuck_program) memory[address] &= value;
}
void cartridge_flash_program_banked(uint16_t address, uint8_t value, uint8_t bank)
{
    ++programs;
    ++banked;
    banked_with = bank;
    memory[0x2000] = bank; /* the bank register, as the real backend leaves it */
    if (!stuck_program) memory[address] &= value;
}
void cartridge_flash_erase(uint16_t address)
{
    ++erases;
    if (!stuck_erase) memset(memory + address, 0xff, 4096);
    if (incomplete_erase) memory[address + 4095] = 0;
}
void cartridge_flash_reset(void) { ++resets; }

static void feed(const void *data, size_t size)
{
    assert(input_used + size <= sizeof(input));
    memcpy(input + input_used, data, size);
    input_used += size;
}
static void steps(unsigned count)
{
    while (count--) protocol_task(now++);
}
static void await_output(size_t count)
{
    unsigned limit = 1500;
    while (output_used < count && limit--) steps(1);
    assert(output_used == count);
}
static void clear_io(void)
{
    input_used = input_read = output_used = 0;
}
static uint8_t status(void)
{
    clear_io();
    feed("STATUS00", 8);
    await_output(10);
    assert(!memcmp(output, "STATUS00", 8));
    assert(output[9] == GBCR_USB_ONLY);
    return output[8];
}
static void fixture(void)
{
    send_ready = true;
    stuck_program = stuck_erase = false;
    wrong_chip = incomplete_erase = false;
    protocol_reset();
    now = 0;
    (void)status();
    clear_io();
    writes = programs = erases = resets = reads = banked = 0;
    banked_with = bank_at_id = 0;
    zero_packets = 0;
    memset(memory, 0xff, sizeof(memory));
}
static void command(const char *text)
{
    clear_io();
    assert(strlen(text) == 8);
    feed(text, 8);
    await_output(8);
    assert(!memcmp(output, text, 8));
}

static void test_identity_and_framing(void)
{
    fixture();
    feed("\r\nREA", 5);
    steps(20);
    assert(output_used == 0);
    feed("DINFOCOMPTIME", 13);
    await_output(64);
    assert(!memcmp(output, "READINFO", 8));
    assert(!memcmp(output + 8, "GBCR-AVR-V3.2.0", 16));
    assert(!memcmp(output + 24, "COMPTIME", 8));
    assert(output[32 + 11] == 0);
    assert(output[48 + 8] == 0);
    assert(writes == 0 && programs == 0 && erases == 0);
}
static void test_unknown_and_partial_timeout(void)
{
    fixture();
    command("BADFRAME");
    assert(status() == PROTOCOL_BAD_COMMAND);
    assert(status() == PROTOCOL_OK);
    clear_io();
    feed("READ", 4);
    steps(1);
    now += 2100;
    steps(1);
    command("READINFO");
    await_output(24);
    assert(status() == PROTOCOL_TRANSFER_TIMEOUT);
}
static void test_backpressure_and_clock_wrap(void)
{
    fixture();
    now = 65530;
    send_ready = false;
    feed("READINFO", 8);
    steps(100);
    assert(!output_used);
    send_ready = true;
    await_output(24);
    assert(status() == PROTOCOL_OK);

    fixture();
    send_ready = false;
    feed("READINFO", 8);
    steps(2100);
    send_ready = true;
    feed("WR000000", 8);
    steps(50);
    assert(!output_used && !writes);
    protocol_reset();
    assert(status() == PROTOCOL_TRANSFER_TIMEOUT);
}

#if !GBCR_USB_ONLY
static void test_read_boundaries_and_binary_data(void)
{
    fixture();
    for (unsigned i = 0; i < sizeof(memory); ++i) memory[i] = (uint8_t)i;
    command("READHDR0");
    await_output(8 + 0x150);
    assert(!memcmp(output + 8, memory, 0x150));
    command("RDBKf000");
    await_output(8 + 4096);
    steps(1);
    assert(zero_packets == 1);
    assert(!memcmp(output + 8, memory + 0xf000, 4096));
    command("RDBKf001");
    assert(status() == PROTOCOL_BAD_ADDRESS);
    command("RDBKzzzz");
    assert(status() == PROTOCOL_BAD_COMMAND);
    command("WRa1230f");
    assert(memory[0xa123] == 0x0f);
    command("WRa12x0f");
    assert(writes == 1);
    assert(status() == PROTOCOL_BAD_COMMAND);
}
static void test_ram_payloads(void)
{
    const char *commands[] = { "RMWR2k00", "RMWR4kA0", "RMWR4kB0" };
    uint8_t data[4096];
    for (unsigned i = 0; i < sizeof(data); ++i) data[i] = (uint8_t)i;
    /* Embedded command words, NUL, lower-case and CR/LF remain binary data. */
    memcpy(data, "WR000000\r\n", 10);
    for (unsigned test = 0; test < 3; ++test) {
        fixture();
        unsigned size = test == 0 ? 2048 : 4096;
        unsigned address = test == 2 ? 0xb000 : 0xa000;
        command("RAMON000");
        command(commands[test]);
        feed(data, size);
        steps(100);
        assert(writes == size + 1);
        assert(!memcmp(memory + address, data, size));
        command("RAMOFF00");
        assert(memory[0] == 0);
    }
}
static void test_flash_buffering_and_programming(void)
{
    uint8_t data[256];
    for (unsigned i = 0; i < sizeof(data); ++i) data[i] = (uint8_t)i;
    fixture();
    command("WRST7f00");
    feed(data, 255);
    steps(20);
    assert(!programs);
    feed(data + 255, 1);
    steps(600);
    assert(programs == 256);
    assert(!memcmp(memory + 0x7f00, data, 256));
    assert(status() == PROTOCOL_OK);

    fixture();
    memory[255] = 0;
    memset(data, 0xff, sizeof(data));
    command("WRST0000");
    feed(data, 256);
    steps(600);
    assert(!programs); /* Entire-block preflight, including the last byte. */
    assert(status() == PROTOCOL_FLASH_VERIFY);

    fixture();
    command("WRST8000");
    memset(data, 0, sizeof(data));
    memcpy(data, "WR000000", 8);
    feed(data, 256);
    steps(100);
    assert(!programs && !writes);
    assert(status() == PROTOCOL_BAD_ADDRESS);
    command("WRST00zz");
    feed(data, 256);
    steps(100);
    assert(!programs && !writes);
    assert(status() == PROTOCOL_BAD_COMMAND);
}
static void test_banked_flash_programming(void)
{
    uint8_t data[256];
    for (unsigned i = 0; i < sizeof(data); ++i) data[i] = (uint8_t)(i ^ 0x5a);
    fixture();
    command("WB7f0012");
    feed(data, 256);
    steps(600);
    assert(programs == 256 && banked == 256 && banked_with == 0x12);
    assert(bank_at_id == 1);          /* the ID command ran with an odd bank */
    assert(memory[0x2000] == 0x12);   /* preflight and polling see the target */
    assert(!memcmp(memory + 0x7f00, data, 256));
    assert(status() == PROTOCOL_OK);

    fixture();
    memory[0x4010] = 0;
    memset(data, 0xff, sizeof(data));
    command("WB400002");
    feed(data, 256);
    steps(600);
    assert(!programs);                /* preflight still covers the block */
    assert(status() == PROTOCOL_FLASH_VERIFY);

    fixture();
    memset(data, 0, sizeof(data));
    memcpy(data, "WR000000", 8);
    command("WB800002");
    feed(data, 256);
    steps(100);
    assert(!programs && !writes);     /* the payload is discarded, not parsed */
    assert(status() == PROTOCOL_BAD_ADDRESS);
    command("WB4080zz");
    feed(data, 256);
    steps(100);
    assert(!programs && !writes);
    assert(status() == PROTOCOL_BAD_COMMAND);

    fixture();
    wrong_chip = true;
    command("WB000004");
    feed(data, 256);
    steps(600);
    assert(!programs);
    assert(status() == PROTOCOL_WRONG_CHIP);

    fixture();
    stuck_program = true;
    command("WB400002");
    feed(data, 256);
    steps(600);
    assert(programs == 1 && resets == 1);
    assert(status() == PROTOCOL_FLASH_TIMEOUT);
}
static void test_flash_completion_and_timeouts(void)
{
    uint8_t data[256] = {0};
    fixture();
    command("DEVIDSST");
    await_output(10);
    assert(output[8] == 0xbf && output[9] == 0xb5);
    memset(memory + 0x7000, 0, 4096);
    command("ESST7000");
    await_output(10);
    assert(erases == 1 && memory[0x7fff] == 0xff);
    assert(status() == PROTOCOL_OK);
    command("ESST8000");
    assert(erases == 1);
    assert(status() == PROTOCOL_BAD_ADDRESS);

    fixture();
    stuck_erase = true;
    memset(memory, 0, 4096);
    command("ESST0000");
    await_output(10);
    assert(output[8] == 0xff && output[9] == 0xff);
    assert(resets == 1);
    assert(status() == PROTOCOL_FLASH_TIMEOUT);

    fixture();
    stuck_program = true;
    command("WRST0000");
    feed(data, 256);
    steps(600);
    assert(programs == 1 && resets == 1);
    assert(status() == PROTOCOL_FLASH_TIMEOUT);

    fixture();
    incomplete_erase = true;
    command("ESST0000");
    await_output(10);
    assert(output[8] == 0xff && output[9] == 0xff);
    assert(status() == PROTOCOL_FLASH_VERIFY);

    fixture();
    wrong_chip = true;
    command("ESST0000");
    await_output(10);
    assert(!erases);
    assert(status() == PROTOCOL_WRONG_CHIP);
    command("WRST0000");
    feed(data, sizeof(data));
    steps(600);
    assert(!programs);
    assert(status() == PROTOCOL_WRONG_CHIP);
}
static void test_binary_timeout_and_session_reset(void)
{
    fixture();
    command("WRST0000");
    feed("partial", 7);
    steps(1);
    now += 2100;
    steps(1);
    feed("WR000000READINFO", 16);
    steps(50);
    assert(output_used == 8 && !writes && !programs);
    protocol_reset();
    assert(status() == PROTOCOL_TRANSFER_TIMEOUT);
    command("READINFO");
    await_output(24);

    fixture();
    command("RMWR2k00");
    feed("abc", 3);
    steps(1);
    assert(writes == 3);
    now += 2100;
    steps(1);
    feed("WR000000", 8);
    steps(50);
    assert(writes == 3);
    protocol_reset();
    assert(status() == PROTOCOL_TRANSFER_TIMEOUT);

    fixture();
    uint8_t data[256] = {0};
    command("WRST0000");
    feed(data, 256);
    steps(260); /* Programming is active when a USB session ends. */
    assert(programs > 0 && programs < 256);
    protocol_reset();
    assert(resets == 1);
    assert(status() == PROTOCOL_SESSION_ABORTED);
    command("READINFO");
    await_output(24);
}
#else
static void test_diagnostic_rejects_cartridge_operations(void)
{
    fixture();
    const char *commands[] = { "READHDR0", "RDBK0000", "DEVIDSST", "RAMON000",
        "RAMOFF00", "WR000000", "ESST0000" };
    for (unsigned i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
        command(commands[i]);
        assert(status() == PROTOCOL_UNAVAILABLE);
    }
    uint8_t data[256] = {0};
    command("WRST0000");
    memcpy(data, "WR000000", 8);
    feed(data, sizeof(data));
    steps(50);
    assert(status() == PROTOCOL_UNAVAILABLE);
    command("WB400002");
    feed(data, sizeof(data));
    steps(50);
    assert(status() == PROTOCOL_UNAVAILABLE);
    assert(!writes && !reads && !programs && !erases);
}
#endif

/* Last: the request cannot be withdrawn, as on the reader, which resets. */
static void test_bootloader_request(void)
{
    fixture();
    assert(!protocol_bootloader_requested());
    command("BOOTLOAD");
    assert(protocol_bootloader_requested());
    clear_io();                     /* locked: nothing is a command any more */
    feed("READINFOWR000000", 16);
    steps(50);
    assert(output_used == 0);
    assert(!writes && !reads && !programs && !erases);
}

int main(void)
{
    test_identity_and_framing();
    test_unknown_and_partial_timeout();
    test_backpressure_and_clock_wrap();
#if !GBCR_USB_ONLY
    test_read_boundaries_and_binary_data();
    test_ram_payloads();
    test_flash_buffering_and_programming();
    test_banked_flash_programming();
    test_flash_completion_and_timeouts();
    test_binary_timeout_and_session_reset();
#else
    test_diagnostic_rejects_cartridge_operations();
#endif
    test_bootloader_request();      /* both images: replace the USB-only one too */
    puts(GBCR_USB_ONLY ? "USB-only protocol tests passed" : "Cartridge protocol tests passed");
    return 0;
}
