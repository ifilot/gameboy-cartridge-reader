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

#ifndef APPLICATIONLOG_H
#define APPLICATIONLOG_H

#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QString>

/** @brief One timestamped Qt diagnostic, retaining its original Unicode message. */
struct LogEntry {
    QDateTime time;
    QtMsgType type;
    QString message;
};

/** @brief Application-owned, thread-safe diagnostic buffer, bounded to 5000 entries.
 * Install one instance before starting jobs and destroy it after all jobs stop.
 * Snapshot/append/clear are synchronized; changed() may be emitted by a worker.
 */
class ApplicationLog final : public QObject {
    Q_OBJECT
public:
    /** @brief Create an uninstalled diagnostic buffer.
     * @param[in] parent Optional QObject owner.
     */
    explicit ApplicationLog(QObject* parent = nullptr);
    /** @brief Restore the prior Qt message handler if this buffer installed it. */
    ~ApplicationLog() override;
    /** @brief Install this buffer as the application's sole Qt message handler. */
    void install();
    /** @brief Capture a diagnostic from any thread.
     * @param[in] type Qt severity.
     * @param[in] message Original Unicode text.
     */
    void append(QtMsgType type, const QString& message);
    /** @brief Take a consistent copy without holding the lock during rendering.
     * @return Retained entries in capture order.
     */
    QList<LogEntry> snapshot() const;
    /** @brief Remove retained entries; subsequent messages continue to be captured. */
    void clear();
    /** @brief Format a diagnostic for text export.
     * @param[in] entry Captured message.
     * @return Local timestamp, severity and Unicode message.
     */
    static QString format(const LogEntry& entry);
    /** @brief Map Qt severity to a minimum-level filter rank.
     * @param[in] type Qt severity.
     * @return Debug=0, info=1, warning=2, critical=3, fatal=4.
     */
    static int rank(QtMsgType type);

signals:
    /** @brief Notify viewers to obtain a fresh snapshot, using a queued connection across threads. */
    void changed();

private:
    mutable QMutex mutex_;
    QList<LogEntry> entries_;
    QtMessageHandler previous_ = nullptr;
    bool installed_ = false;
    static ApplicationLog* active_;
    static QMutex handler_mutex_;
    /** @brief Route Qt diagnostics to the installed instance.
     * @param[in] type Qt severity.
     * @param[in] context Qt source context, not retained in the compact log.
     * @param[in] message Original Unicode message.
     */
    static void handler(QtMsgType type, const QMessageLogContext& context, const QString& message);
};
#endif
