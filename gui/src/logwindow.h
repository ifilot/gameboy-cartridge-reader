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

#ifndef LOGWINDOW_H
#define LOGWINDOW_H
#include <QWidget>
#include <QTimer>

class ApplicationLog;
class QPlainTextEdit;
class QLineEdit;
class QComboBox;
class QCheckBox;
class QLabel;

/** @brief Live diagnostics viewer with search, severity filtering and UTF-8 export. */
class LogWindow final : public QWidget {
    Q_OBJECT
public:
    /** @brief Create a viewer borrowing the application log.
     * @param[in] log Buffer that must outlive the viewer.
     * @param[in] parent Optional widget owner; the viewer remains a separate window.
     */
    explicit LogWindow(ApplicationLog& log, QWidget* parent = nullptr);
protected:
    /** @brief Refresh retained diagnostics when reopening the viewer.
     * @param[in,out] event Widget show event forwarded to QWidget.
     */
    void showEvent(QShowEvent* event) override;
private:
    ApplicationLog& log_;
    QPlainTextEdit* text_;
    QLineEdit* search_;
    QComboBox* level_;
    QCheckBox* follow_;
    QLabel* count_;
    QTimer refresh_timer_;
    /** @brief Render a consistent filtered snapshot without forcing scrolling when follow is off. */
    void refresh();
    /** @brief Atomically export the currently visible diagnostics as UTF-8 text. */
    void save();
};
#endif
