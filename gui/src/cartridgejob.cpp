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

#include "cartridgejob.h"
#include "serial_interface.h"
#include <QDebug>
#include <stdexcept>
#include <utility>

namespace { struct Cancelled {}; }

CartridgeJob::CartridgeJob(CartridgeRequest request, QObject* parent)
    : QThread(parent), request_(std::move(request)) {}

void CartridgeJob::check_cancelled()
{
    if (isInterruptionRequested()) throw Cancelled{};
}

void CartridgeJob::run()
{
    // Construct and destroy QSerialPort on this thread, including every failure path.
    SerialInterface serial(request_.port.toStdString(), request_.baudrate);
    bool ram_enabled = false;
    bool rom_banking_touched = false;
    try {
        check_cancelled();
        serial.open_port();
        identity_ = QString::fromStdString(serial.get_board_info());
        using Task = CartridgeRequest::Task;
        switch (request_.task) {
        case Task::Connect:
            build_time_ = QString::fromStdString(serial.get_compile_time());
            break;
        case Task::Header:
            data_ = serial.read_header();
            break;
        case Task::BackupRom: {
            if (request_.rom_banks < 2 || request_.rom_banks > 512)
                throw std::runtime_error("Invalid ROM bank count.");
            const unsigned int limit = request_.mapper == 0 ? 2 : request_.mapper == 2 ? 16 : request_.mapper == 5 ? 512 : 128;
            if (request_.rom_banks > limit) throw std::runtime_error("ROM size exceeds this mapper's supported bank range.");
            rom_banking_touched = true;
            const int total = int(request_.rom_banks * 4);
            for (unsigned int bank = 0; bank < request_.rom_banks; ++bank) {
                check_cancelled();
                serial.change_rom_bank(bank, request_.mapper);
                // Standard MBC1 maps banks 20/40/60 into the lower window in mode 1.
                const unsigned int base = bank == 0 || (request_.mapper == 1 && !(bank & 0x1f)) ? 0 : 4;
                for (unsigned int sector = 0; sector < 4; ++sector) {
                    check_cancelled();
                    data_ += serial.read_sector(base + sector);
                    emit progress(int(bank * 4 + sector + 1), total, tr("Reading ROM"));
                }
            }
            break;
        }
        case Task::BackupSave:
        case Task::RestoreSave: {
            const bool writing = request_.task == Task::RestoreSave;
            const unsigned int size = request_.ram_kib * 1024;
            if (!size || size > 131072 || !request_.ram_banks || request_.ram_banks > 16 ||
                (writing && request_.payload.size() != size))
                throw std::runtime_error("Invalid save-memory size or payload.");
            serial.prepare_ram(request_.mapper);
            rom_banking_touched = request_.mapper == 1;
            const unsigned int chunks = (size + 4095) / 4096;
            for (unsigned int chunk = 0; chunk < chunks; ++chunk) {
                check_cancelled();
                if (!(chunk & 1)) {
                    if (ram_enabled) serial.set_ram(false);
                    ram_enabled = false;
                    serial.change_ram_bank(chunk / 2);
                    serial.set_ram(true);
                    ram_enabled = true;
                }
                const unsigned int length = qMin(4096u, size - chunk * 4096);
                if (writing) {
                    const auto expected = request_.payload.mid(chunk * 4096, length);
                    serial.write_ram(expected, chunk & 1);
                    if (serial.read_sector(0x0a + (chunk & 1)).first(length) != expected)
                        throw std::runtime_error("Save restore verification failed. The cartridge save may be incomplete.");
                } else data_ += serial.read_sector(0x0a + (chunk & 1)).first(length);
                emit progress(int(chunk + 1), int(chunks), writing ? tr("Restoring and verifying save") : tr("Reading save"));
            }
            serial.set_ram(false);
            ram_enabled = false;
            break;
        }
        case Task::FlashRom: {
            if (request_.payload.size() != 32768) throw std::runtime_error("Flash ROM must be exactly 32768 bytes.");
            const auto id = serial.get_chip_id();
            if (id != 0xbfb5 && id != 0xbfb6 && id != 0xbfb7)
                throw std::runtime_error(QStringLiteral("Unsupported flash chip ID: %1. Insert an SST39SF0x0 writable cartridge.")
                                         .arg(id, 4, 16, QLatin1Char('0')).toStdString());
            for (unsigned int page = 0; page < 128; ++page) {
                check_cancelled();
                if (!(page & 15)) serial.erase_sector(page * 256);
                serial.burn_block(page * 256, request_.payload.mid(page * 256, 256));
                emit progress(int(page + 1), 128, tr("Writing ROM"));
            }
            for (unsigned int sector = 0; sector < 8; ++sector) {
                check_cancelled();
                const auto block = serial.read_sector(sector);
                if (block != request_.payload.mid(sector * 4096, 4096))
                    throw std::runtime_error(QStringLiteral("ROM verification failed in sector %1.").arg(sector).toStdString());
                emit progress(int(sector + 1), 8, tr("Verifying ROM"));
            }
            break;
        }
        }
        check_cancelled();
    } catch (const Cancelled&) {
        cancelled_ = true;
        data_.clear();
        qInfo() << "Operation cancelled at a block boundary";
    } catch (const std::exception& exception) {
        error_ = QString::fromUtf8(exception.what());
        data_.clear();
        qWarning().noquote() << "Reader operation failed:" << error_;
    }
    if (ram_enabled && serial.synchronized()) {
        try { serial.set_ram(false); }
        catch (const std::exception& exception) { qWarning() << "Could not disable RAM:" << exception.what(); }
    }
    if (rom_banking_touched && serial.synchronized()) {
        try { serial.change_rom_bank(0, request_.mapper); }
        catch (const std::exception& exception) { qWarning() << "Could not restore the ROM window:" << exception.what(); }
    }
    serial.close_port();
}
