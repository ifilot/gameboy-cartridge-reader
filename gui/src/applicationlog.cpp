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

#include "applicationlog.h"
#include <QMutexLocker>
#include <cstdio>
#include <stdexcept>

ApplicationLog* ApplicationLog::active_ = nullptr;
QMutex ApplicationLog::handler_mutex_;
ApplicationLog::ApplicationLog(QObject* parent) : QObject(parent) {}
ApplicationLog::~ApplicationLog()
{
    QMutexLocker lock(&handler_mutex_);
    if (installed_) {
        qInstallMessageHandler(previous_);
        active_ = nullptr;
    }
}
void ApplicationLog::install()
{
    QMutexLocker lock(&handler_mutex_);
    if (installed_) return;
    if (active_) throw std::logic_error("A diagnostic buffer is already installed.");
    active_ = this;
    previous_ = qInstallMessageHandler(handler);
    installed_ = true;
}
void ApplicationLog::handler(QtMsgType type, const QMessageLogContext&, const QString& message)
{
    {
        QMutexLocker lock(&handler_mutex_);
        if (active_) active_->append(type, message);
    }
    const auto text = message.toUtf8();
    std::fprintf(stderr, "%s\n", text.constData());
}
void ApplicationLog::append(QtMsgType type, const QString& message)
{
    {
        QMutexLocker lock(&mutex_);
        entries_.append({QDateTime::currentDateTime(), type, message});
        if (entries_.size() > 5000) entries_.removeFirst();
    }
    emit changed();
}
QList<LogEntry> ApplicationLog::snapshot() const
{
    QMutexLocker lock(&mutex_);
    return entries_;
}
void ApplicationLog::clear()
{
    { QMutexLocker lock(&mutex_); entries_.clear(); }
    emit changed();
}
int ApplicationLog::rank(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return 0;
    case QtInfoMsg: return 1;
    case QtWarningMsg: return 2;
    case QtCriticalMsg: return 3;
    case QtFatalMsg: return 4;
    }
    return 0;
}
QString ApplicationLog::format(const LogEntry& entry)
{
    const char* levels[] = {"DEBUG", "INFO", "WARNING", "ERROR", "FATAL"};
    return QStringLiteral("%1  %2  %3").arg(entry.time.toString("yyyy-MM-dd HH:mm:ss.zzz"),
        QString::fromLatin1(levels[rank(entry.type)]).leftJustified(7), entry.message);
}
