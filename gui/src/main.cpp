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

#include "mainwindow.h"
#include "applicationlog.h"
#include "config.h"
#include <QApplication>
#include <QDebug>
#include <QMessageBox>
#include <exception>

/** @brief Own logging and windows for the duration of the Qt event loop.
 * @param[in] argc Command-line argument count.
 * @param[in] argv Command-line arguments passed to QApplication.
 * @return Qt exit status, or 1 when startup fails.
 */
int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("GBCR");
    QApplication::setApplicationVersion(PROGRAM_VERSION);
    QApplication::setOrganizationName("retrohacks.nl");
    ApplicationLog log;
    log.install();
    try {
        MainWindow window(log);
        window.show();
        return app.exec();
    } catch (const std::exception& error) {
        qCritical() << "Startup failed:" << error.what();
        QMessageBox::critical(nullptr, QObject::tr("GBCR could not start"), QString::fromUtf8(error.what()));
        return 1;
    }
}
