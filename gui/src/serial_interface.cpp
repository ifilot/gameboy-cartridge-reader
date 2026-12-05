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

#include "serial_interface.h"
#include <QDebug>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QThread>
#include <stdexcept>

namespace {
/** @brief Raise a protocol/transport failure without retrying an operation.
 * @param[in] message User-readable failure description.
 */
[[noreturn]] void fail(const QString& message) { throw std::runtime_error(message.toStdString()); }
/** @brief Decode the firmware 3 status extension for diagnostics.
 * @param[in] code Raw firmware status byte.
 * @return Description, including an unknown-code fallback.
 */
QString status_text(uint8_t code)
{
    switch (code) {
    case 1: return QStringLiteral("invalid command");
    case 2: return QStringLiteral("invalid address");
    case 3: return QStringLiteral("transfer timeout; reconnect the reader");
    case 4: return QStringLiteral("flash completion timeout");
    case 5: return QStringLiteral("verification failed or flash requires erasing");
    case 6: return QStringLiteral("cartridge commands unavailable in diagnostic firmware");
    case 7: return QStringLiteral("unsupported flash chip");
    case 8: return QStringLiteral("operation interrupted by a USB session change");
    default: return QStringLiteral("unknown error %1").arg(code);
    }
}
}

SerialInterface::SerialInterface(const std::string& portname, int baudrate, int timeout_ms)
    : portname_(QString::fromStdString(portname)), baudrate_(baudrate), timeout_ms_(timeout_ms)
{
    if (timeout_ms <= 0) fail(QStringLiteral("Serial deadline must be positive."));
}

void SerialInterface::open_port()
{
    if (port_ && port_->isOpen()) fail(QStringLiteral("Serial port is already open."));
    port_ = std::make_unique<QSerialPort>(portname_);
    if (!port_->setBaudRate(baudrate_) || !port_->setDataBits(QSerialPort::Data8) ||
        !port_->setStopBits(QSerialPort::OneStop) || !port_->setParity(QSerialPort::NoParity) ||
        !port_->setFlowControl(QSerialPort::NoFlowControl) || !port_->open(QIODevice::ReadWrite))
        fail(QStringLiteral("Cannot open %1: %2").arg(portname_, port_->errorString()));
    synchronized_ = true;
    firmware_ = QVersionNumber();
    port_->setDataTerminalReady(true);
    qInfo().noquote() << "Opened" << portname_ << "at" << baudrate_ << "baud";
}

void SerialInterface::close_port()
{
    if (port_) {
        port_->close();
        port_.reset();
    }
}

void SerialInterface::write_all(const QByteArray& bytes)
{
    if (!port_ || !port_->isOpen()) fail(QStringLiteral("The reader is not connected."));
    QElapsedTimer timer;
    timer.start();
    if (port_->write(bytes) != bytes.size()) {
        synchronized_ = false;
        fail(QStringLiteral("Cannot queue serial data: %1").arg(port_->errorString()));
    }
    while (port_->bytesToWrite()) {
        const int left = timeout_ms_ - int(timer.elapsed());
        if (left <= 0 || !port_->waitForBytesWritten(left)) {
            synchronized_ = false;
            fail(QStringLiteral("Writing to %1 failed: %2").arg(portname_, port_->errorString()));
        }
    }
}

QByteArray SerialInterface::read_exact(qsizetype length)
{
    QByteArray result;
    QElapsedTimer timer;
    timer.start();
    while (result.size() < length) {
        result += port_->read(length - result.size());
        if (result.size() == length) break;
        const int left = timeout_ms_ - int(timer.elapsed());
        if (left <= 0 || !port_->waitForReadyRead(left)) {
            synchronized_ = false;
            fail(QStringLiteral("No complete response from %1 (%2 of %3 bytes). Check USB and reconnect the reader.")
                 .arg(portname_).arg(result.size()).arg(length));
        }
    }
    return result;
}

void SerialInterface::send_command(const QByteArray& command)
{
    if (command.size() != 8) fail(QStringLiteral("Internal error: GBCR commands must be eight bytes."));
    qDebug().noquote() << "Command:" << command;
    write_all(command);
    if (read_exact(8) != command) {
        synchronized_ = false;
        fail(QStringLiteral("Unexpected response to %1. Reconnect the reader.").arg(QString::fromLatin1(command)));
    }
}

QByteArray SerialInterface::request(const QByteArray& command, qsizetype length)
{
    send_command(command);
    return read_exact(length);
}

std::string SerialInterface::get_board_info()
{
    const auto bytes = request("READINFO", 16);
    const QString identity = QString::fromLatin1(bytes.constData(), bytes.indexOf('\0') < 0 ? bytes.size() : bytes.indexOf('\0'));
    const QRegularExpression pattern(QStringLiteral("^GBCR-(?:AVR|8515)-V([0-9]+\\.[0-9]+\\.[0-9]+)$"));
    const auto match = pattern.match(identity);
    if (!match.hasMatch()) fail(QStringLiteral("This port did not identify as a GBCR reader: %1").arg(identity));
    firmware_ = QVersionNumber::fromString(match.captured(1));
    if (firmware_.majorVersion() >= 3) {
        const auto status = request("STATUS00", 2);
        if (uint8_t(status[1])) fail(QStringLiteral("USB-only diagnostic firmware is installed. Flash the full reader firmware to use cartridges."));
        if (uint8_t(status[0])) qWarning().noquote() << "Previous reader error:" << status_text(uint8_t(status[0]));
    }
    qInfo().noquote() << "Reader:" << identity;
    return identity.toStdString();
}

std::string SerialInterface::get_compile_time()
{
    auto bytes = request("COMPTIME", 32);
    bytes.replace('\0', ' ');
    const auto text = QString::fromLatin1(bytes);
    const auto match = QRegularExpression(QStringLiteral("([A-Za-z]{3}\\s+[0-9]+\\s+[0-9]{4}).*(\\d{2}:\\d{2}:\\d{2})")).match(text);
    return match.hasMatch() ? (match.captured(1) + ' ' + match.captured(2)).toStdString() : "Unknown";
}

QByteArray SerialInterface::read_header() { return request("READHDR0", 0x150); }
QByteArray SerialInterface::read_sector(unsigned int sector_addr)
{
    if (sector_addr > 15) fail(QStringLiteral("Invalid cartridge sector index."));
    return request(QStringLiteral("RDBK%1").arg(sector_addr * 0x1000, 4, 16, QLatin1Char('0')).toLatin1(), 4096);
}

void SerialInterface::write_address(uint16_t address, uint8_t value)
{
    send_command(QStringLiteral("WR%1%2").arg(address, 4, 16, QLatin1Char('0')).arg(value, 2, 16, QLatin1Char('0')).toLatin1());
}

void SerialInterface::change_rom_bank(unsigned int bank_id, unsigned int mapper_type)
{
    switch (mapper_type) {
    case 0: break;
    case 1:
        write_address(0x6000, bank_id && !(bank_id & 0x1f) ? 1 : 0);
        write_address(0x4000, (bank_id >> 5) & 3);
        write_address(0x2100, (bank_id & 0x1f) ? bank_id & 0x1f : 1);
        break;
    case 2: write_address(0x2100, bank_id & 0x0f); break;
    case 3: write_address(0x2100, bank_id & 0x7f); break;
    case 5:
        write_address(0x2100, bank_id & 0xff);
        write_address(0x3000, (bank_id >> 8) & 1);
        break;
    default: fail(QStringLiteral("This cartridge mapper is not supported for ROM backup."));
    }
}
void SerialInterface::prepare_ram(unsigned int mapper_type)
{
    if (mapper_type == 1) write_address(0x6000, 1);
}
void SerialInterface::change_ram_bank(unsigned int bank_id)
{
    if (bank_id > 15) fail(QStringLiteral("Invalid RAM bank index."));
    write_address(0x4000, uint8_t(bank_id));
}
void SerialInterface::set_ram(bool enable) { send_command(enable ? "RAMON000" : "RAMOFF00"); }

void SerialInterface::check_status()
{
    if (firmware_.majorVersion() < 3) return;
    const auto status = request("STATUS00", 2);
    if (uint8_t(status[1])) fail(QStringLiteral("USB-only diagnostic firmware cannot access cartridges."));
    if (uint8_t(status[0])) fail(QStringLiteral("Reader error: %1.").arg(status_text(uint8_t(status[0]))));
}
void SerialInterface::write_ram(const QByteArray& data, bool upper)
{
    if (data.size() != 2048 && data.size() != 4096) fail(QStringLiteral("RAM payload must have exactly 2048 or 4096 bytes."));
    send_command(data.size() == 2048 ? "RMWR2k00" : upper ? "RMWR4kB0" : "RMWR4kA0");
    write_all(data);
    check_status();
}
void SerialInterface::erase_sector(unsigned int addr)
{
    if (addr > 0x7000 || (addr & 0xfff)) fail(QStringLiteral("Invalid SST sector address."));
    const auto response = request(QStringLiteral("ESST%1").arg(addr, 4, 16, QLatin1Char('0')).toLatin1(), 2);
    check_status();
    if (uint8_t(response[0]) == 0xff && uint8_t(response[1]) == 0xff)
        fail(QStringLiteral("Flash sector erase failed. Check the cartridge and debug log."));
}
void SerialInterface::burn_block(unsigned int addr, const QByteArray& data)
{
    if (addr > 0x7f00 || (addr & 0xff) || data.size() != 256) fail(QStringLiteral("Invalid SST programming block."));
    send_command(QStringLiteral("WRST%1").arg(addr, 4, 16, QLatin1Char('0')).toLatin1());
    write_all(data);
    if (firmware_.majorVersion() >= 3) check_status();
    else QThread::msleep(100); // Legacy firmware has no completion response; final read-back is still mandatory.
}
uint16_t SerialInterface::get_chip_id()
{
    const auto id = request("DEVIDSST", 2);
    return (uint16_t(uint8_t(id[0])) << 8) | uint8_t(id[1]);
}
