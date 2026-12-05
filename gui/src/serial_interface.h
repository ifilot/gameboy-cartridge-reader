/****************************************************************************
 *                                                                          *
 *   GBCR                                                                   *
 *   Copyright (C) 2021 Ivo Filot <ivo@ivofilot.nl>                         *
 *                                                                          *
 *   This program is free software: you can redistribute it and/or modify   *
 *   it under the terms of the GNU Lesser General Public License as         *
 *   published by the Free Software Foundation, either version 3 of the     *
 *   License, or (at your option) any later version.                        *
 *                                                                          *
 *   This program is distributed in the hope that it will be useful,        *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of         *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the          *
 *   GNU General Public License for more details.                           *
 *                                                                          *
 *   You should have received a copy of the GNU General Public license      *
 *   along with this program.  If not, see <https://www.gnu.org/licenses/>. *
 *                                                                          *
 ****************************************************************************/

#ifndef SERIAL_INTERFACE_H
#define SERIAL_INTERFACE_H

#include <QByteArray>
#include <QSerialPort>
#include <QString>
#include <QVersionNumber>
#include <cstdint>
#include <memory>
#include <string>

/** @brief Synchronous GBCR protocol client. Create, use and destroy on one thread.
 * Each request has a finite deadline and validates its exact command echo.
 * Transport/protocol errors throw std::runtime_error; never retry writes blindly.
 */
class SerialInterface {
public:
    /** @brief Configure a closed serial client.
     * @param[in] portname OS serial device name, such as COM5.
     * @param[in] baudrate Device baud rate, normally 115200.
     * @param[in] timeout_ms Maximum milliseconds for one read or write phase; positive.
     */
    explicit SerialInterface(const std::string& portname, int baudrate = 115200, int timeout_ms = 3000);
    /** @brief Open 8N1 without flow control; throw if unavailable or misconfigured. */
    void open_port();
    /** @brief Close the port and release its resources on the calling thread. */
    void close_port();
    /** @brief Validate the reader identity and cache its firmware version.
     * @return Firmware identity without trailing NUL padding.
     * Rejects the USB-only diagnostic firmware because cartridge commands are unavailable.
     */
    std::string get_board_info();
    /** @brief Read the firmware's build timestamp.
     * @return Human-readable date/time, or "Unknown" if the fields cannot be parsed.
     */
    std::string get_compile_time();
    /** @brief Read the cartridge's first 336 bytes.
     * @return Complete header, or throw on a short response.
     */
    QByteArray read_header();
    /** @brief Read a 4096-byte region of the cartridge's current address window.
     * @param[in] sector_addr Sector index 0..15, not a byte address or ROM bank.
     * @return Exactly 4096 bytes; throw on invalid index or failed transfer.
     */
    QByteArray read_sector(unsigned int sector_addr);
    /** @brief Select a ROM bank for a supported mapper.
     * @param[in] bank_id Logical 16 KiB bank index, including MBC5's ninth bit.
     * @param[in] mapper_type Internal mapper ID: 0, 1, 2, 3 or 5.
     * MBC1 banks 0x20/0x40/0x60 must subsequently be read through the lower window.
     */
    void change_rom_bank(unsigned int bank_id, unsigned int mapper_type);
    /** @brief Select RAM banking mode where required.
     * @param[in] mapper_type Internal mapper ID; MBC1 requires mode 1.
     */
    void prepare_ram(unsigned int mapper_type);
    /** @brief Select the RAM bank while board SRAM select is inactive.
     * @param[in] bank_id RAM bank index, 0..15.
     */
    void change_ram_bank(unsigned int bank_id);
    /** @brief Write one RAM payload and check firmware status when supported.
     * @param[in] data Exactly 2048 or 4096 bytes.
     * @param[in] upper Write at B000 instead of A000 for a 4096-byte payload.
     */
    void write_ram(const QByteArray& data, bool upper);
    /** @brief Erase and check a 4096-byte SST sector.
     * @param[in] addr Aligned byte address 0000..7000.
     */
    void erase_sector(unsigned int addr);
    /** @brief Program one SST block and await completion on firmware 3+.
     * @param[in] addr Aligned byte address 0000..7F00.
     * @param[in] data Exactly 256 bytes. Callers must independently verify read-back.
     */
    void burn_block(unsigned int addr, const QByteArray& data);
    /** @brief Read the SST manufacturer and model ID.
     * @return Unsigned big-endian ID, such as BFB5.
     */
    uint16_t get_chip_id();
    /** @brief Control mapper RAM enable and board SRAM chip select.
     * @param[in] enable True to enable; false to disable both.
     */
    void set_ram(bool enable);

    /** @brief Report whether command framing remains known after a failure.
     * @return False after a partial transfer or bad echo; close instead of sending cleanup commands.
     */
    bool synchronized() const { return synchronized_; }
private:
    bool synchronized_ = true;
    QString portname_;
    int baudrate_;
    int timeout_ms_;
    std::unique_ptr<QSerialPort> port_;
    QVersionNumber firmware_;
    /** @brief Write a full payload before its deadline.
     * @param[in] bytes Data to enqueue and flush to the OS serial driver.
     */
    void write_all(const QByteArray& bytes);
    /** @brief Receive a fixed-length frame, retaining subsequent bytes for the next frame.
     * @param[in] length Required byte count.
     * @return Complete frame; throw on timeout or transport failure.
     */
    QByteArray read_exact(qsizetype length);
    /** @brief Send an eight-byte command and validate its echo.
     * @param[in] command Exact wire command.
     */
    void send_command(const QByteArray& command);
    /** @brief Execute a command with a fixed-size response.
     * @param[in] command Exact eight-byte wire command.
     * @param[in] length Response length excluding the echo.
     * @return Complete response bytes.
     */
    QByteArray request(const QByteArray& command, qsizetype length);
    /** @brief Write one mapper register.
     * @param[in] address Cartridge byte address.
     * @param[in] value Register value.
     */
    void write_address(uint16_t address, uint8_t value);
    /** @brief Query/consume firmware 3+ status and throw on a reported operation failure. */
    void check_status();
};
#endif
