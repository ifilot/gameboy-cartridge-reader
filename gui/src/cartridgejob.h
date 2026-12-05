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

#ifndef CARTRIDGEJOB_H
#define CARTRIDGEJOB_H

#include <QByteArray>
#include <QString>
#include <QThread>
#include <cstdint>

/** @brief Immutable inputs copied into one exclusive reader operation. */
struct CartridgeRequest {
    enum class Task { Connect, Header, BackupRom, BackupSave, RestoreSave, FlashRom };
    Task task = Task::Connect;
    QString port;
    int baudrate = 115200;
    QByteArray payload;
    unsigned int mapper = 0;
    unsigned int rom_banks = 2;
    unsigned int ram_banks = 0;
    unsigned int ram_kib = 0;
};

/** @brief Background operation with a thread-local serial client and bounded I/O.
 * Result access is valid only after finished() and wait(). Configure before start;
 * requestInterruption() cancels between blocks. Writes may then be partial.
 */
class CartridgeJob final : public QThread {
    Q_OBJECT
public:
    /** @brief Copy an operation's inputs; the optional parent owns the job.
     * @param[in] request Complete operation inputs, not shared mutable state.
     * @param[in] parent Optional owner; do not destroy while the job runs.
     */
    explicit CartridgeJob(CartridgeRequest request, QObject* parent = nullptr);
    /** @brief Return operation data after the thread has finished.
     * @return Header, ROM, or save bytes; empty for operations without a payload result.
     */
    const QByteArray& data() const { return data_; }
    /** @brief Return a caught operation failure after the thread finishes.
     * @return Error text, or empty on success/cancellation.
     */
    const QString& error() const { return error_; }
    /** @brief Return the validated reader identity after the thread finishes.
     * @return Firmware identity, or empty if identity validation failed.
     */
    const QString& identity() const { return identity_; }
    /** @brief Return the firmware timestamp after the thread finishes.
     * @return Timestamp for a connection operation, otherwise empty.
     */
    const QString& build_time() const { return build_time_; }
    /** @brief Report whether interruption stopped this operation.
     * @return True only after a requested cancellation was observed.
     */
    bool cancelled() const { return cancelled_; }

signals:
    /** @brief Report completed blocks on the GUI thread through a queued connection.
     * @param[in] completed Completed block count.
     * @param[in] total Total blocks in the current phase.
     * @param[in] phase Human-readable phase, such as Reading ROM or Verifying ROM.
     */
    void progress(int completed, int total, const QString& phase);

protected:
    /** @brief Run one operation, catching failures and closing serial resources before finished(). */
    void run() override;

private:
    CartridgeRequest request_;
    QByteArray data_;
    QString error_, identity_, build_time_;
    bool cancelled_ = false;
    /** @brief Stop at a block boundary when requestInterruption() was called. */
    void check_cancelled();
};
#endif
