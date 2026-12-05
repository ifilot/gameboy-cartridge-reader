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

#include "logwindow.h"
#include "applicationlog.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QVBoxLayout>

LogWindow::LogWindow(ApplicationLog& log, QWidget* parent)
    : QWidget(parent, Qt::Window), log_(log)
{
    setWindowTitle(tr("Debug log — GBCR"));
    setObjectName("debugLogWindow");
    setWindowIcon(QIcon(":/assets/img/logo.ico"));
    resize(920, 520);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 20);
    auto* title = new QLabel(tr("Debug log"));
    QFont heading = title->font(); heading.setPointSize(heading.pointSize() + 6); heading.setBold(true);
    title->setFont(heading);
    layout->addWidget(title);
    auto* tools = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("logSearch");
    search_->setPlaceholderText(tr("Search messages…"));
    search_->setClearButtonEnabled(true);
    tools->addWidget(search_, 1);
    level_ = new QComboBox;
    level_->setObjectName("logSeverity");
    level_->addItems({tr("All levels"), tr("Info and above"), tr("Warnings and errors"), tr("Errors only")});
    tools->addWidget(level_);
    layout->addLayout(tools);
    text_ = new QPlainTextEdit;
    text_->setObjectName("logText");
    text_->setReadOnly(true);
    text_->setLineWrapMode(QPlainTextEdit::NoWrap);
    text_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    text_->setPlaceholderText(tr("Diagnostics will appear here while you use the reader."));
    layout->addWidget(text_, 1);
    auto* footer = new QHBoxLayout;
    count_ = new QLabel;
    footer->addWidget(count_, 1);
    follow_ = new QCheckBox(tr("Follow latest"));
    follow_->setChecked(true);
    footer->addWidget(follow_);
    auto* copy = new QPushButton(tr("Copy"));
    auto* save_button = new QPushButton(tr("Save log…"));
    auto* clear = new QPushButton(tr("Clear"));
    footer->addWidget(copy); footer->addWidget(save_button); footer->addWidget(clear);
    layout->addLayout(footer);
    refresh_timer_.setSingleShot(true);
    refresh_timer_.setInterval(100);
    connect(&refresh_timer_, &QTimer::timeout, this, &LogWindow::refresh);
    // Coalesce bursts and always resnapshot; queued signals may arrive after Clear.
    connect(&log_, &ApplicationLog::changed, this, [this] {
        if (isVisible() && !refresh_timer_.isActive()) refresh_timer_.start();
    }, Qt::QueuedConnection);
    connect(search_, &QLineEdit::textChanged, this, &LogWindow::refresh);
    connect(level_, &QComboBox::currentIndexChanged, this, &LogWindow::refresh);
    connect(follow_, &QCheckBox::toggled, this, &LogWindow::refresh);
    connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(text_->toPlainText()); });
    connect(save_button, &QPushButton::clicked, this, &LogWindow::save);
    connect(clear, &QPushButton::clicked, &log_, &ApplicationLog::clear);
    refresh();
}

void LogWindow::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void LogWindow::refresh()
{
    const auto entries = log_.snapshot();
    QStringList lines;
    for (const auto& entry : entries) {
        const auto line = ApplicationLog::format(entry);
        if (ApplicationLog::rank(entry.type) >= level_->currentIndex() && line.contains(search_->text(), Qt::CaseInsensitive))
            lines.append(line);
    }
    const auto selection = text_->textCursor();
    const int position = text_->verticalScrollBar()->value();
    const auto rendered = lines.join('\n');
    if (text_->toPlainText() != rendered) {
        text_->setPlainText(rendered);
        if (!follow_->isChecked()) {
            auto cursor = text_->textCursor();
            cursor.setPosition(qMin(selection.anchor(), text_->document()->characterCount() - 1));
            cursor.setPosition(qMin(selection.position(), text_->document()->characterCount() - 1), QTextCursor::KeepAnchor);
            text_->setTextCursor(cursor);
        }
    }
    text_->verticalScrollBar()->setValue(follow_->isChecked() ? text_->verticalScrollBar()->maximum() : position);
    count_->setText(tr("%1 of %2 entries · newest 5,000 retained").arg(lines.size()).arg(entries.size()));
}

void LogWindow::save()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Save debug log"), "gbcr-debug.log", tr("Log files (*.log *.txt)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const auto bytes = text_->toPlainText().toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        QMessageBox::critical(this, tr("Could not save log"), file.errorString());
}
