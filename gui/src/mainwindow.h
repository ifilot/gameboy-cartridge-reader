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

#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QByteArray>
#include <QElapsedTimer>
#include <array>
#include "cartridgejob.h"
#include "gameboydata.h"

class ApplicationLog;
class LogWindow;
class QComboBox;
class QLabel;
class QPushButton;
class QProgressBar;

/** @brief Reader workflow and presentation; all serial work runs in one exclusive job. */
class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    /** @brief Construct a disconnected window and discover compatible serial ports.
     * @param[in] log Application-owned log buffer; must outlive this window.
     * @param[in] parent Optional widget owner.
     */
    explicit MainWindow(ApplicationLog& log, QWidget* parent = nullptr);
    /** @brief Request cancellation and join any active job during application shutdown. */
    ~MainWindow() override;
protected:
    /** @brief Prevent destruction of an active worker; cancel or wait before closing.
     * @param[in,out] event Ignored while a job is running, otherwise accepted.
     */
    void closeEvent(QCloseEvent* event) override;
private:
    using Task = CartridgeRequest::Task;
    ApplicationLog& log_;
    LogWindow* log_window_;
    CartridgeJob* job_ = nullptr;
    Task task_ = Task::Connect;
    QComboBox* ports_;
    QComboBox* bundled_;
    QPushButton *refresh_, *connect_, *header_button_, *rom_button_, *save_button_, *restore_button_, *browse_rom_, *flash_button_, *cancel_;
    QLabel *connection_, *connection_icon_, *reader_, *instruction_, *phase_, *flash_file_;
    std::array<QLabel*, 9> fields_{};
    std::array<QLabel*, 9> field_icons_{}; ///< Status marks beside cartridge fields; null for the title.
    QProgressBar* progress_;
    GameboyData cartridge_;
    QByteArray header_, flash_data_;
    QString port_, target_path_;
    int baudrate_ = 115200;
    bool connected_ = false;
    QElapsedTimer elapsed_;
    /** @brief Build menus and the connection, cartridge, write and progress panels. */
    void build_interface();
    /** @brief Derive every action's enabled state from connection, valid header and busy state. */
    void update_actions();
    /** @brief Refresh port choices without opening devices or showing startup errors. */
    void scan_ports();
    /** @brief Connect to the selected port or discard the current session. */
    void toggle_connection();
    /** @brief Start one background operation with copied inputs.
     * @param[in] task Requested operation; ignored while another job runs.
     */
    void start_job(Task task);
    /** @brief Consume the stopped job, handle failures and restore the action state. */
    void finish_job();
    /** @brief Validate header fields and refresh cartridge details; throws on invalid metadata. */
    void display_header();
    /** @brief Reset cached cartridge information when switching devices or after writes. */
    void clear_header();
    /** @brief How a cartridge field's value should be marked. */
    enum class Mark { None, Good, Bad, Pending, Off };
    /** @brief Show a cartridge field's value with a matching status mark.
     * @param[in] index Field index into fields_.
     * @param[in] text Plain-text value.
     * @param[in] mark Status mark; Bad also colours the value.
     */
    void set_field(size_t index, const QString& text, Mark mark = Mark::None);
    /** @brief Show the reader connection state next to its status light.
     * @param[in] text Plain-text status.
     * @param[in] good True when connected, false when idle; attention states pass warn.
     * @param[in] warn True when the connection failed and needs the user's attention.
     */
    void set_connection(const QString& text, bool good, bool warn = false);
    /** @brief Choose a ROM/save destination and start a backup.
     * @param[in] save True for save RAM, false for ROM.
     */
    void backup(bool save);
    /** @brief Validate a save file and ask before overwriting cartridge RAM. */
    void restore_save();
    /** @brief Load an exact 32 KiB file for the writable-cartridge panel. */
    void choose_flash_file();
    /** @brief Ask before erasing/programming the selected writable cartridge. */
    void flash_rom();
    /** @brief Display failure details without allowing device text to become rich text.
     * @param[in] title Dialog title.
     * @param[in] message User-readable diagnostic.
     */
    void show_error(const QString& title, const QString& message);
    /** @brief Show product identity, licensing, runtime/build details and support links. */
    void show_about();
    /** @brief Build support diagnostics for About and debug-log exports.
     * @return Product, Qt, build, platform and reader details as plain text.
     */
    QString diagnostics() const;
};
#endif
