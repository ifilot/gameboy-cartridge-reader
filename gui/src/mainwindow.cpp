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
#include "logwindow.h"
#include "gameboycamera.h"
#include "config.h"
#include "uistyle.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSerialPortInfo>
#include <QStatusBar>
#include <QSysInfo>
#include <QVBoxLayout>
#include <algorithm>
#include <stdexcept>

namespace {
/** @brief Create selectable plain text, preventing device/file text from becoming markup.
 * @param[in] text Initial label contents.
 * @return Unparented label; its destination layout takes ownership.
 */
QLabel* plain_label(const QString& text = {})
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setWordWrap(true);
    return label;
}
/** @brief Limit actions to implemented mapper families.
 * @param[in] mapper Internal mapper index.
 * @return True for ROM-only, MBC1/2/3/5 and Camera's compatible ROM banking.
 */
bool supported_mapper(unsigned int mapper) { return mapper == 0 || mapper == 1 || mapper == 2 || mapper == 3 || mapper == 5; }
/** @brief Read a bounded, fixed-size input before starting hardware work.
 * @param[in] path Local file or Qt resource path.
 * @param[in] expected_size Exact required byte count.
 * @return Complete contents; throw on size or I/O failure.
 */
QByteArray read_file(const QString& path, qsizetype expected_size)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error(file.errorString().toStdString());
    if (file.size() != expected_size) throw std::runtime_error(QStringLiteral("This file must contain exactly %1 bytes.").arg(expected_size).toStdString());
    const auto bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) throw std::runtime_error(file.errorString().toStdString());
    return bytes;
}
/** @brief Replace a backup atomically; throw if writing or commit fails.
 * @param[in] path User-selected destination.
 * @param[in] data Complete backup data.
 */
void save_file(const QString& path, const QByteArray& data)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        throw std::runtime_error(file.errorString().toStdString());
}
/** @brief Make a cross-platform filename suggestion from an untrusted cartridge title.
 * @param[in] title Decoded cartridge title.
 * @return Sanitized base name, with a nonempty fallback.
 */
QString safe_title(const QString& title)
{
    auto name = title;
    name.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|\x00-\x1f])")), "_");
    name = name.trimmed();
    return name.isEmpty() ? QStringLiteral("cartridge") : name;
}
}

MainWindow::MainWindow(ApplicationLog& log, QWidget* parent) : QMainWindow(parent), log_(log)
{
    setWindowTitle(tr("Game Boy Cartridge Reader"));
    setWindowIcon(QIcon(":/assets/img/logo.ico"));
    setObjectName("mainWindow");
    resize(980, 470);
    log_window_ = new LogWindow(log_, this);
    build_interface();
    clear_header();
    scan_ports();
    qInfo().noquote() << diagnostics();
}

MainWindow::~MainWindow()
{
    if (job_) {
        job_->requestInterruption();
        job_->wait();
    }
}

void MainWindow::build_interface()
{
    using ui::Glyph;
    auto* file_menu = menuBar()->addMenu(tr("&File"));
    auto* camera = file_menu->addAction(ui::icon(Glyph::Camera), tr("Open Game Boy Camera save…"));
    connect(camera, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Open camera save"), {}, tr("Save files (*.sav)"));
        if (path.isEmpty()) return;
        try {
            auto* viewer = new GameboyCamera(read_file(path, 131072), this);
            viewer->setWindowFlag(Qt::Window);
            viewer->setAttribute(Qt::WA_DeleteOnClose);
            viewer->show();
        } catch (const std::exception& error) { show_error(tr("Could not open camera save"), QString::fromUtf8(error.what())); }
    });
    file_menu->addSeparator();
    auto* quit = file_menu->addAction(ui::icon(Glyph::Power), tr("Quit"));
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    auto* help = menuBar()->addMenu(tr("&Help"));
    auto* logs = help->addAction(ui::icon(Glyph::Terminal), tr("Debug log…"));
    logs->setShortcut(Qt::Key_F2);
    connect(logs, &QAction::triggered, this, [this] { log_window_->show(); log_window_->raise(); log_window_->activateWindow(); });
    auto* about = help->addAction(ui::icon(Glyph::Info), tr("About GBCR…"));
    about->setObjectName("aboutAction");
    connect(about, &QAction::triggered, this, &MainWindow::show_about);

    auto* central = new QWidget;
    setCentralWidget(central);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(14, 14, 14, 10);
    layout->setSpacing(12);
    auto* columns = new QHBoxLayout;
    columns->setSpacing(12);
    layout->addLayout(columns, 1);
    auto tall = [](QPushButton* button, Glyph glyph) {
        button->setIcon(ui::icon(glyph));
        button->setMinimumHeight(34);
    };

    // Column 1: what the reader found on the cartridge.
    auto* details = new ui::Card(Glyph::Cartridge, tr("Cartridge"));
    auto* title = plain_label(QString::fromUtf8("—"));
    title->setObjectName("cartridgeField0");
    auto title_font = title->font();
    title_font.setBold(true);
    title_font.setPointSizeF(title_font.pointSizeF() + 5);
    title->setFont(title_font);
    fields_[0] = title;
    details->body()->addWidget(title);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(5);
    grid->setColumnMinimumWidth(1, 16);
    grid->setColumnStretch(2, 1);
    const QString sections[] = { tr("Hardware"), tr("Compatibility"), tr("Integrity") };
    const QString labels[] = { {}, tr("Mapper"), tr("ROM size"), tr("Save memory"), tr("Super Game Boy"),
        tr("Game Boy Color"), tr("Nintendo logo"), tr("Header checksum"), tr("ROM checksum") };
    int row = 0;
    for (size_t i = 1; i < fields_.size(); ++i) {
        if (i == 1 || i == 4 || i == 6) {
            auto* caption = new QLabel(sections[i == 1 ? 0 : i == 4 ? 1 : 2].toUpper());
            auto font = caption->font();
            font.setBold(true);
            font.setPointSizeF(font.pointSizeF() - 1.5);
            font.setLetterSpacing(QFont::PercentageSpacing, 106);
            caption->setFont(font);
            ui::mute(caption);
            caption->setContentsMargins(0, i == 1 ? 2 : 10, 0, 2);
            grid->addWidget(caption, row++, 0, 1, 3);
        }
        auto* label = new QLabel(labels[i]);
        ui::mute(label);
        field_icons_[i] = new QLabel;
        field_icons_[i]->setFixedSize(16, 16);
        field_icons_[i]->setObjectName(QStringLiteral("cartridgeMark%1").arg(i));
        fields_[i] = plain_label(QString::fromUtf8("—"));
        fields_[i]->setObjectName(QStringLiteral("cartridgeField%1").arg(i));
        grid->addWidget(label, row, 0);
        grid->addWidget(field_icons_[i], row, 1, Qt::AlignVCenter);
        grid->addWidget(fields_[i], row++, 2);
    }
    details->body()->addLayout(grid);
    details->body()->addStretch();
    columns->addWidget(details, 4);

    // Column 2: the reader connection, then what to do with the inserted cartridge.
    auto* reader_tools = new QVBoxLayout;
    reader_tools->setSpacing(12);
    columns->addLayout(reader_tools, 4);
    auto* connection_box = new ui::Card(Glyph::Usb, tr("Reader"));
    auto* port_row = new QHBoxLayout;
    port_row->setSpacing(6);
    ports_ = new QComboBox;
    ports_->setObjectName("serialPorts");
    ports_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ports_->setMinimumContentsLength(10);
    auto* port_label = new QLabel(tr("&Port"));
    port_label->setBuddy(ports_);
    port_row->addWidget(port_label);
    port_row->addWidget(ports_, 1);
    refresh_ = new QPushButton; refresh_->setObjectName("refreshPorts");
    refresh_->setIcon(ui::icon(Glyph::Refresh));
    refresh_->setToolTip(tr("Refresh the list of serial ports"));
    refresh_->setAccessibleName(tr("Refresh"));
    port_row->addWidget(refresh_);
    connection_box->body()->addLayout(port_row);
    auto* status_row = new QHBoxLayout;
    status_row->setSpacing(8);
    connection_icon_ = new QLabel;
    connection_icon_->setFixedSize(12, 12);
    connection_ = plain_label(); connection_->setObjectName("connectionStatus");
    connection_->setWordWrap(false);
    auto connection_font = connection_->font();
    connection_font.setBold(true);
    connection_->setFont(connection_font);
    connect_ = new QPushButton(tr("Connect")); connect_->setObjectName("connectReader");
    connect_->setMinimumWidth(116);
    status_row->addWidget(connection_icon_);
    status_row->addWidget(connection_, 1);
    status_row->addWidget(connect_);
    connection_box->body()->addLayout(status_row);
    reader_ = plain_label(tr("Connect your GBCR, then choose its serial port."));
    ui::mute(reader_, true);
    connection_box->body()->addWidget(reader_);
    set_connection(tr("Not connected"), false);
    connect(refresh_, &QPushButton::clicked, this, &MainWindow::scan_ports);
    connect(connect_, &QPushButton::clicked, this, &MainWindow::toggle_connection);
    connect(ports_, &QComboBox::currentIndexChanged, this, &MainWindow::update_actions);
    reader_tools->addWidget(connection_box);

    auto* operations = new ui::Card(Glyph::Transfer, tr("Cartridge operations"));
    auto* actions = new QGridLayout;
    actions->setSpacing(8);
    header_button_ = new QPushButton(tr("Read header")); header_button_->setObjectName("readHeader");
    rom_button_ = new QPushButton(tr("Back up ROM…")); rom_button_->setObjectName("backupRom");
    save_button_ = new QPushButton(tr("Back up save…")); save_button_->setObjectName("backupSave");
    restore_button_ = new QPushButton(tr("Restore save…")); restore_button_->setObjectName("restoreSave");
    tall(header_button_, Glyph::Search);
    tall(rom_button_, Glyph::Download);
    tall(save_button_, Glyph::Save);
    tall(restore_button_, Glyph::Upload);
    actions->addWidget(header_button_, 0, 0);
    actions->addWidget(rom_button_, 0, 1);
    actions->addWidget(save_button_, 1, 0);
    actions->addWidget(restore_button_, 1, 1);
    actions->setColumnStretch(0, 1);
    actions->setColumnStretch(1, 1);
    operations->body()->addLayout(actions);
    instruction_ = plain_label();
    ui::mute(instruction_, true);
    operations->body()->addWidget(instruction_);
    operations->body()->addStretch();
    header_button_->setToolTip(tr("Read cartridge information before choosing a backup or restore operation."));
    rom_button_->setToolTip(tr("Read the whole ROM and save it as a .gb or .gbc file."));
    save_button_->setToolTip(tr("Read the cartridge's save memory and store it as a .sav file."));
    restore_button_->setToolTip(tr("Overwrite the save stored on the cartridge with a compatible .sav file."));
    reader_tools->addWidget(operations, 1);
    connect(header_button_, &QPushButton::clicked, this, [this] { start_job(Task::Header); });
    connect(rom_button_, &QPushButton::clicked, this, [this] { backup(false); });
    connect(save_button_, &QPushButton::clicked, this, [this] { backup(true); });
    connect(restore_button_, &QPushButton::clicked, this, &MainWindow::restore_save);

    // Column 3: programming the writable homebrew cartridge.
    auto* flash_box = new ui::Card(Glyph::Chip, tr("Flash cartridge"));
    auto* cartridge_image = new QLabel;
    cartridge_image->setPixmap(ui::cartridge_art(QSize(112, 126), devicePixelRatioF()));
    cartridge_image->setAlignment(Qt::AlignCenter);
    flash_box->body()->addWidget(cartridge_image);
    auto* chip = new QLabel(tr("SST39SF0x0 · 32 KiB"));
    chip->setAlignment(Qt::AlignCenter);
    ui::mute(chip, true);
    flash_box->body()->addWidget(chip);
    flash_box->body()->addSpacing(4);
    bundled_ = new QComboBox;
    bundled_->setObjectName("bundledRoms");
    bundled_->addItem(tr("Select bundled ROM…"), QString());
    bundled_->addItem(tr("Flappybird"), ":/assets/roms/flappybird.gb");
    bundled_->addItem(tr("Quartet"), ":/assets/roms/quartet.gb");
    bundled_->addItem(tr("Diagnostics cartridge"), ":/assets/roms/diagnostics.gb");
    flash_box->body()->addWidget(bundled_);
    browse_rom_ = new QPushButton(tr("Browse ROM…")); browse_rom_->setObjectName("chooseRom");
    browse_rom_->setIcon(ui::icon(Glyph::Folder));
    flash_box->body()->addWidget(browse_rom_);
    flash_file_ = plain_label();
    ui::mute(flash_file_, true);
    flash_box->body()->addWidget(flash_file_);
    flash_box->body()->addStretch();
    flash_button_ = new QPushButton(tr("Write and verify ROM…")); flash_button_->setObjectName("flashRom");
    tall(flash_button_, Glyph::Bolt);
    flash_button_->setToolTip(tr("Erase the cartridge, write the selected ROM, and verify every byte."));
    flash_box->body()->addWidget(flash_button_);
    columns->addWidget(flash_box, 3);
    connect(browse_rom_, &QPushButton::clicked, this, &MainWindow::choose_flash_file);
    connect(bundled_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index == 0) { flash_data_.clear(); flash_file_->clear(); }
        else {
            try {
                flash_data_ = read_file(bundled_->currentData().toString(), 32768);
                flash_file_->setText(tr("%1 · %2 bytes").arg(bundled_->currentText()).arg(flash_data_.size()));
            } catch (const std::exception& error) { flash_data_.clear(); show_error(tr("Could not load ROM"), QString::fromUtf8(error.what())); }
        }
        update_actions();
    });
    connect(flash_button_, &QPushButton::clicked, this, &MainWindow::flash_rom);

    // Full-width strip: progress of the running operation.
    auto* progress_row = new QHBoxLayout;
    progress_row->setSpacing(10);
    phase_ = plain_label(tr("Ready")); phase_->setObjectName("operationStatus");
    phase_->setWordWrap(false);
    progress_ = new QProgressBar; progress_->setObjectName("operationProgress");
    progress_->setRange(0, 100); progress_->setValue(0);
    progress_->setTextVisible(false);
    progress_row->addWidget(phase_);
    progress_row->addWidget(progress_, 1);
    cancel_ = new QPushButton(tr("Cancel")); cancel_->setObjectName("cancelOperation");
    cancel_->setIcon(ui::icon(Glyph::Stop));
    cancel_->setToolTip(tr("Stop after the current block. A write may be incomplete."));
    progress_row->addWidget(cancel_);
    connect(cancel_, &QPushButton::clicked, this, [this] {
        if (job_) { job_->requestInterruption(); cancel_->setEnabled(false); phase_->setText(tr("Cancelling after the current block…")); }
    });
    layout->addLayout(progress_row);
    statusBar()->setSizeGripEnabled(true);
}

void MainWindow::set_field(size_t index, const QString& text, Mark mark)
{
    auto* field = fields_[index];
    field->setText(text);
    auto palette = field->palette();
    const bool placeholder = text == QString::fromUtf8("—");
    palette.setColor(QPalette::WindowText, ui::colour(mark == Mark::Bad ? ui::Tone::Bad : placeholder ? ui::Tone::Muted : ui::Tone::Text));
    field->setPalette(palette);
    auto* icon = field_icons_[index];
    if (!icon) return;
    QIcon mark_icon;
    switch (mark) {
    case Mark::Good: mark_icon = ui::icon(ui::Glyph::CheckCircle, ui::Tone::Good); break;
    case Mark::Bad: mark_icon = ui::icon(ui::Glyph::CrossCircle, ui::Tone::Bad); break;
    case Mark::Pending: mark_icon = ui::icon(ui::Glyph::Clock, ui::Tone::Muted); break;
    case Mark::Off: mark_icon = ui::icon(ui::Glyph::Minus, ui::Tone::Muted); break;
    case Mark::None: icon->clear(); return;
    }
    icon->setPixmap(mark_icon.pixmap(icon->size(), devicePixelRatioF()));
}

void MainWindow::set_connection(const QString& text, bool good, bool warn)
{
    connection_->setText(text);
    const auto tone = warn ? ui::Tone::Warning : good ? ui::Tone::Good : ui::Tone::Muted;
    connection_icon_->setPixmap(ui::icon(ui::Glyph::Dot, tone).pixmap(connection_icon_->size(), devicePixelRatioF()));
}

void MainWindow::scan_ports()
{
    if (job_ || connected_) return;
    const auto selected = ports_->currentData().toString();
    ports_->clear();
    auto devices = QSerialPortInfo::availablePorts();
    std::sort(devices.begin(), devices.end(), [](const auto& a, const auto& b) { return a.portName() < b.portName(); });
    for (const auto& port : devices) {
        const bool avr = port.vendorIdentifier() == 0x2341 && port.productIdentifier() == 0x0036;
        const bool ftdi = port.vendorIdentifier() == 0x0403 && port.productIdentifier() == 0x6001;
        if (!avr && !ftdi) continue;
        ports_->addItem(QStringLiteral("%1 — %2").arg(port.portName(), port.description()), port.portName());
        ports_->setItemData(ports_->count() - 1, avr ? 115200 : 512000, Qt::UserRole + 1);
    }
    const int previous = ports_->findData(selected);
    if (previous >= 0) ports_->setCurrentIndex(previous);
    if (!ports_->count()) {
        ports_->setPlaceholderText(tr("No ports found"));
        reader_->setText(tr("Connect your GBCR and choose Refresh. If Windows reports an unknown USB device, check firmware and USB first."));
    } else reader_->setText(tr("Select your GBCR and connect. Other devices may share these USB IDs."));
    update_actions();
}

void MainWindow::update_actions()
{
    const bool busy = job_ != nullptr;
    const bool identified = header_.size() == 0x150;
    const bool mapper = identified && supported_mapper(cartridge_.get_mapper_id());
    const bool ram = identified && mapper && cartridge_.get_ram_size_kb(uint8_t(header_[0x149])) > 0;
    ports_->setEnabled(!busy && !connected_);
    refresh_->setEnabled(!busy && !connected_);
    connect_->setEnabled(!busy && (connected_ || ports_->currentIndex() >= 0));
    connect_->setText(connected_ ? tr("Disconnect") : tr("Connect"));
    connect_->setIcon(ui::icon(connected_ ? ui::Glyph::Unplug : ui::Glyph::Plug));
    header_button_->setEnabled(connected_ && !busy);
    rom_button_->setEnabled(connected_ && !busy && mapper);
    save_button_->setEnabled(connected_ && !busy && ram);
    restore_button_->setEnabled(connected_ && !busy && ram);
    const bool rom_selected = flash_data_.size() == 32768;
    flash_button_->setEnabled(connected_ && !busy && rom_selected);
    flash_file_->setVisible(rom_selected);
    instruction_->setVisible(!instruction_->text().isEmpty());
    cancel_->setEnabled(busy);
    bundled_->setEnabled(!busy);
    browse_rom_->setEnabled(!busy);
}

void MainWindow::toggle_connection()
{
    if (connected_) {
        connected_ = false; clear_header();
        set_connection(tr("Not connected"), false);
        reader_->setText(tr("Select a reader and connect."));
        update_actions(); return;
    }
    if (ports_->currentIndex() < 0) return;
    port_ = ports_->currentData().toString();
    baudrate_ = ports_->currentData(Qt::UserRole + 1).toInt();
    start_job(Task::Connect);
}

void MainWindow::start_job(Task task)
{
    if (job_ || (task != Task::Connect && !connected_)) return;
    if (task == Task::Header) clear_header();
    CartridgeRequest request;
    request.task = task; request.port = port_; request.baudrate = baudrate_;
    if (header_.size() == 0x150) {
        request.mapper = cartridge_.get_mapper_id();
        request.rom_banks = cartridge_.get_nr_banks(uint8_t(header_[0x148]));
        request.ram_kib = cartridge_.get_ram_size_kb(uint8_t(header_[0x149]));
        request.ram_banks = cartridge_.get_nr_ram_banks(uint8_t(header_[0x149]));
    }
    request.payload = task == Task::FlashRom ? flash_data_ : task == Task::RestoreSave ? read_file(target_path_, request.ram_kib * 1024) : QByteArray();
    task_ = task;
    job_ = new CartridgeJob(std::move(request), this);
    elapsed_.start();
    progress_->setRange(0, 0);
    phase_->setText(task == Task::Connect ? tr("Connecting to reader…") : tr("Starting operation…"));
    connect(job_, &CartridgeJob::progress, this, [this](int done, int total, const QString& phase) {
        progress_->setRange(0, total); progress_->setValue(done);
        const auto seconds = elapsed_.elapsed() / 1000.0;
        phase_->setText(tr("%1 · %2 / %3 blocks · %4 s").arg(phase).arg(done).arg(total).arg(seconds, 0, 'f', 1));
    });
    connect(job_, &QThread::finished, this, &MainWindow::finish_job);
    update_actions();
    job_->start();
}

void MainWindow::finish_job()
{
    auto* finished = job_;
    finished->wait(); // Result access and QThread destruction are safe only after run() returns.
    job_ = nullptr;
    progress_->setRange(0, 100);
    const auto error = finished->error();
    const bool cancelled = finished->cancelled();
    const auto bytes = finished->data();
    const auto identity = finished->identity();
    const auto build = finished->build_time();
    finished->deleteLater();
    if (task_ == Task::FlashRom) clear_header();
    if (!error.isEmpty()) {
        connected_ = false; clear_header();
        set_connection(tr("Connection needs attention"), false, true);
        reader_->setText(tr("Check the reader, then reconnect. Details are available in the debug log (F2)."));
        phase_->setText(tr("Operation failed")); progress_->setValue(0);
        show_error(tr("Reader operation failed"), error);
    } else if (cancelled) {
        phase_->setText(task_ == Task::FlashRom || task_ == Task::RestoreSave ? tr("Cancelled. The cartridge write may be incomplete.")
            : task_ == Task::BackupRom || task_ == Task::BackupSave ? tr("Cancelled. No backup file was saved.") : tr("Reader operation cancelled."));
        progress_->setValue(0);
    } else {
        try {
            progress_->setValue(100);
            switch (task_) {
            case Task::Connect:
                connected_ = true;
                set_connection(tr("Connected · %1").arg(port_), true);
                reader_->setText(tr("%1 · firmware built %2").arg(identity, build));
                instruction_->setText(tr("Insert a cartridge, then choose Read header."));
                phase_->setText(tr("Reader ready"));
                qInfo().noquote() << "Connected to" << port_ << identity << "Firmware build:" << build;
                break;
            case Task::Header:
                header_ = bytes;
                display_header();
                phase_->setText(tr("Cartridge information read in %1 s").arg(elapsed_.elapsed() / 1000.0, 0, 'f', 2));
                break;
            case Task::BackupRom: {
                if (bytes.size() != cartridge_.get_nr_banks(uint8_t(header_[0x148])) * 16384)
                    throw std::runtime_error("The ROM backup length does not match the cartridge header.");
                save_file(target_path_, bytes);
                uint16_t checksum = 0;
                for (qsizetype i = 0; i < bytes.size(); ++i)
                    if (i != 0x14e && i != 0x14f) checksum += uint8_t(bytes[i]);
                const auto expected = (uint16_t(uint8_t(header_[0x14e])) << 8) | uint8_t(header_[0x14f]);
                set_field(8, checksum == expected ? tr("Valid · 0x%1").arg(checksum, 4, 16, QLatin1Char('0')) : tr("Mismatch · calculated 0x%1").arg(checksum, 4, 16, QLatin1Char('0')),
                    checksum == expected ? Mark::Good : Mark::Bad);
                phase_->setText(checksum == expected ? tr("ROM backup saved · checksum valid") : tr("ROM backup saved · checksum mismatch; inspect or repeat the dump"));
                if (checksum != expected) qWarning() << "ROM backup checksum mismatch";
                statusBar()->showMessage(tr("Saved %1").arg(target_path_));
                break;
            }
            case Task::BackupSave:
                save_file(target_path_, bytes);
                phase_->setText(tr("Save backup written · %1 bytes").arg(bytes.size()));
                statusBar()->showMessage(tr("Saved %1").arg(target_path_));
                break;
            case Task::RestoreSave: phase_->setText(tr("Save restored and read-back verified")); break;
            case Task::FlashRom: phase_->setText(tr("ROM written and verified · all 32,768 bytes match")); break;
            }
            qInfo().noquote() << phase_->text();
        } catch (const std::exception& exception) {
            if (task_ == Task::Header) clear_header();
            phase_->setText(tr("Operation could not be completed"));
            show_error(tr("Could not complete operation"), QString::fromUtf8(exception.what()));
        }
    }
    update_actions();
}

void MainWindow::clear_header()
{
    header_.clear();
    for (size_t i = 0; i < fields_.size(); ++i) set_field(i, QString::fromUtf8("—"));
    instruction_->setText(connected_ ? tr("Insert a cartridge, then choose Read header.") : QString());
}

void MainWindow::display_header()
{
    if (header_.size() != 0x150) throw std::runtime_error("Incomplete cartridge header.");
    const auto type = uint8_t(header_[0x147]);
    const auto rom = uint8_t(header_[0x148]);
    const auto ram = uint8_t(header_[0x149]);
    set_field(1, QString::fromStdString(cartridge_.get_type(type)));
    set_field(2, QString::fromStdString(cartridge_.get_rom_size(rom)));
    set_field(3, QString::fromStdString(cartridge_.get_ram_size(ram)));
    const bool color = uint8_t(header_[0x143]) == 0x80 || uint8_t(header_[0x143]) == 0xc0;
    set_field(0, QString::fromLatin1(header_.mid(0x134, color ? 15 : 16)).section(QChar('\0'), 0, 0).trimmed());
    const bool super = uint8_t(header_[0x146]) == 3;
    set_field(4, super ? tr("Supported") : tr("No"), super ? Mark::Good : Mark::Off);
    set_field(5, color ? tr("Supported") : tr("No"), color ? Mark::Good : Mark::Off);
    const auto logo = QByteArray::fromHex("CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDDDD999BBBB67636E0EECCCDDDC999FBBB9333E");
    const bool logo_ok = header_.mid(0x104, 48) == logo;
    set_field(6, logo_ok ? tr("Valid") : tr("Invalid"), logo_ok ? Mark::Good : Mark::Bad);
    uint8_t checksum = 0;
    for (int i = 0x134; i <= 0x14c; ++i) checksum -= uint8_t(header_[i]) + 1;
    const bool header_ok = checksum == uint8_t(header_[0x14d]);
    set_field(7, header_ok ? tr("Valid") : tr("Invalid"), header_ok ? Mark::Good : Mark::Bad);
    set_field(8, tr("Pending full ROM read"), Mark::Pending);
    instruction_->setText(supported_mapper(cartridge_.get_mapper_id()) ? QString() : tr("This mapper is not supported for backup or restore."));
}

void MainWindow::backup(bool save)
{
    const bool color = header_.size() > 0x143 && (uint8_t(header_[0x143]) == 0x80 || uint8_t(header_[0x143]) == 0xc0);
    const auto extension = save ? ".sav" : color ? ".gbc" : ".gb";
    target_path_ = QFileDialog::getSaveFileName(this, save ? tr("Save cartridge backup") : tr("Save ROM backup"),
        safe_title(fields_[0]->text()) + extension, save ? tr("Save files (*.sav)") : tr("ROM files (*.gb *.gbc *.bin)"));
    if (!target_path_.isEmpty()) start_job(save ? Task::BackupSave : Task::BackupRom);
}

void MainWindow::restore_save()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("Choose save to restore"), {}, tr("Save files (*.sav)"));
    if (path.isEmpty()) return;
    const auto expected = cartridge_.get_ram_size_kb(uint8_t(header_[0x149])) * 1024;
    if (QFileInfo(path).size() != expected) { show_error(tr("Incompatible save"), tr("This cartridge needs exactly %1 bytes.").arg(expected)); return; }
    if (QMessageBox::warning(this, tr("Replace cartridge save?"), tr("Restore %1 to %2?\n\nThis overwrites the cartridge's current save.")
        .arg(QFileInfo(path).fileName(), fields_[0]->text()), QMessageBox::Cancel | QMessageBox::Yes, QMessageBox::Cancel) != QMessageBox::Yes) return;
    target_path_ = path;
    try { start_job(Task::RestoreSave); }
    catch (const std::exception& error) { show_error(tr("Could not open save"), QString::fromUtf8(error.what())); }
}

void MainWindow::choose_flash_file()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("Choose 32 KiB ROM"), {}, tr("ROM files (*.gb *.gbc *.bin)"));
    if (path.isEmpty()) return;
    try {
        const auto bytes = read_file(path, 32768);
        if (bytes.size() != 32768) throw std::runtime_error("The writable cartridge requires exactly 32768 bytes.");
        bundled_->setCurrentIndex(0);
        flash_data_ = bytes;
        flash_file_->setText(tr("%1 · 32 KiB").arg(QFileInfo(path).fileName()));
    } catch (const std::exception& error) { show_error(tr("Could not load ROM"), QString::fromUtf8(error.what())); }
    update_actions();
}

void MainWindow::flash_rom()
{
    if (QMessageBox::warning(this, tr("Erase and write cartridge?"),
        tr("Write %1 to the writable cartridge on %2?\n\nThe existing ROM will be erased. Insert an SST39SF0x0 cartridge before continuing.")
        .arg(flash_file_->text(), port_), QMessageBox::Cancel | QMessageBox::Yes, QMessageBox::Cancel) != QMessageBox::Yes) return;
    start_job(Task::FlashRom);
}

void MainWindow::show_error(const QString& title, const QString& message)
{
    qWarning().noquote() << title << message;
    QMessageBox box(QMessageBox::Critical, title, message, QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

QString MainWindow::diagnostics() const
{
    return tr("GBCR %1\nQt %2 (built with %3)\nBuild %4 · %5 %6\n%7 · %8\nReader: %9")
        .arg(PROGRAM_VERSION, QString::fromLatin1(qVersion()), QString::fromLatin1(QT_VERSION_STR),
             QString::fromLatin1(GIT_HASH), QString::fromLatin1(__DATE__), QString::fromLatin1(__TIME__),
             QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(), connected_ ? reader_->text() : tr("not connected"));
}

void MainWindow::show_about()
{
    QDialog dialog(this);
    dialog.setObjectName("aboutDialog");
    dialog.setWindowTitle(tr("About GBCR"));
    dialog.resize(540, 420);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(28, 24, 28, 20); layout->setSpacing(16);
    auto* top = new QHBoxLayout;
    auto* logo = new QLabel;
    logo->setPixmap(QPixmap(":/assets/img/logo.png").scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    top->addWidget(logo);
    auto* text = new QVBoxLayout;
    auto* title = new QLabel(tr("Game Boy Cartridge Reader"));
    auto font = title->font(); font.setBold(true); font.setPointSize(font.pointSize() + 5); title->setFont(font);
    text->addWidget(title); text->addWidget(new QLabel(tr("Version %1 · Qt 6 desktop application").arg(PROGRAM_VERSION)));
    top->addLayout(text, 1); layout->addLayout(top);
    layout->addWidget(plain_label(tr("Read and back up Game Boy and Game Boy Color cartridges, manage save files, and program writable homebrew cartridges.")));
    auto* links = new QLabel(tr("Created by Ivo Filot · <a href=\"https://github.com/ifilot/gameboy-cartridge-reader\">Project and source code</a><br>"
        "Open source under <a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GPLv3</a>. Built with Qt, available under "
        "<a href=\"https://www.gnu.org/licenses/lgpl-3.0.html\">LGPLv3</a>. "
        "Icons from <a href=\"https://lucide.dev\">Lucide</a> (ISC license)."));
    links->setWordWrap(true); links->setOpenExternalLinks(true); layout->addWidget(links);
    auto* details = plain_label(diagnostics()); details->setObjectName("aboutDiagnostics"); layout->addWidget(details);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* copy = buttons->addButton(tr("Copy diagnostics"), QDialogButtonBox::ActionRole);
    connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(diagnostics()); });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons); dialog.exec();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (job_) {
        event->ignore();
        statusBar()->showMessage(tr("An operation is running. Use Cancel or wait for it to finish before closing."), 6000);
    } else {
        log_window_->close();
        event->accept();
    }
}
