#include <QtTest>
#include "applicationlog.h"
#include "mainwindow.h"
#include "logwindow.h"
#include "gameboycamera.h"
#include "gameboydata.h"
#include "cartridgejob.h"
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QListWidget>
#include <QDir>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <thread>

class GuiTests : public QObject {
    Q_OBJECT
private slots:
    void logging_is_bounded_and_thread_safe() {
        ApplicationLog log;
        std::thread a([&] { for (int i = 0; i < 3000; ++i) log.append(QtInfoMsg, QString::fromUtf8("Cartridge 🎮 %1").arg(i)); });
        std::thread b([&] { for (int i = 0; i < 3000; ++i) log.append(QtWarningMsg, QString::number(i)); });
        a.join(); b.join();
        QCOMPARE(log.snapshot().size(), 5000);
        const auto text = ApplicationLog::format({QDateTime::currentDateTime(), QtInfoMsg, "message %1 %2"});
        QVERIFY(text.endsWith("message %1 %2"));
        log.clear(); QCOMPARE(log.snapshot().size(), 0);
    }
    void log_filters_and_clear() {
        ApplicationLog log;
        log.append(QtDebugMsg, "debug detail");
        log.append(QtWarningMsg, QString::fromUtf8("USB café"));
        LogWindow window(log);
        window.show();
        log.append(QtInfoMsg, "Opened COM5 at 115200 baud");
        if (qEnvironmentVariableIsSet("GBCR_CAPTURE_DIR")) {
            window.show();
            window.grab().save(qEnvironmentVariable("GBCR_CAPTURE_DIR") + "/debug-log.png");
        }
        auto* text = window.findChild<QPlainTextEdit*>("logText");
        QVERIFY(text->toPlainText().contains("debug detail"));
        window.findChild<QComboBox*>("logSeverity")->setCurrentIndex(2);
        QVERIFY(!text->toPlainText().contains("debug detail"));
        QVERIFY(text->toPlainText().contains(QString::fromUtf8("USB café")));
        window.findChild<QLineEdit*>("logSearch")->setText("not found");
        QVERIFY(text->toPlainText().isEmpty());
        window.findChild<QLineEdit*>("logSearch")->clear();
        log.clear();
        QTRY_VERIFY(text->toPlainText().isEmpty());
    }
    void disconnected_actions_and_about() {
        ApplicationLog log;
        MainWindow window(log);
        window.show();
        if (qEnvironmentVariableIsSet("GBCR_CAPTURE_DIR")) {
            QDir().mkpath(qEnvironmentVariable("GBCR_CAPTURE_DIR"));
            window.grab().save(qEnvironmentVariable("GBCR_CAPTURE_DIR") + "/main.png");
        }
        QVERIFY(!window.findChild<QPushButton*>("backupRom")->isEnabled());
        QVERIFY(!window.findChild<QPushButton*>("restoreSave")->isEnabled());
        QVERIFY(window.findChild<QPushButton*>("flashRom")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("flashRom")->isEnabled());
        QVERIFY(!window.findChild<QPushButton*>("cancelOperation")->isEnabled());
        QTimer::singleShot(100, &window, [&] {
            auto* about = window.findChild<QDialog*>("aboutDialog");
            QVERIFY(about);
            QVERIFY(about->findChild<QLabel*>("aboutDiagnostics")->text().contains("Qt 6."));
            if (qEnvironmentVariableIsSet("GBCR_CAPTURE_DIR"))
                about->grab().save(qEnvironmentVariable("GBCR_CAPTURE_DIR") + "/about.png");
            about->reject();
        });
        window.findChild<QAction*>("aboutAction")->trigger();
    }
    void metadata_bounds_and_bank_counts() {
        GameboyData info;
        QCOMPARE(info.get_nr_banks(6), 128u);
        QCOMPARE(info.get_nr_ram_banks(5), uint8_t(8));
        info.get_type(0xfc); QCOMPARE(info.get_mapper_id(), 5u);
        info.get_type(0x08); QCOMPARE(info.get_mapper_id(), 0u);
        info.get_type(0x04); QCOMPARE(info.get_mapper_id(), 255u);
        QVERIFY_EXCEPTION_THROWN(info.get_nr_ram_banks(255), std::out_of_range);
        QVERIFY_EXCEPTION_THROWN(info.get_ram_size_kb(255), std::out_of_range);
    }
    void invalid_camera_save_is_rejected() {
        QVERIFY_EXCEPTION_THROWN(GameboyCamera(QByteArray(256, '\0')), std::runtime_error);
        GameboyCamera camera(QByteArray(131072, '\0'));
        QCOMPARE(camera.findChild<QListWidget*>()->currentRow(), 0);
    }
    void worker_reports_failed_open() {
        CartridgeRequest request;
        request.port = "GBCR_NONEXISTENT_PORT";
        CartridgeJob job(request);
        job.start(); QVERIFY(job.wait(5000));
        QVERIFY(!job.error().isEmpty());
        QVERIFY(job.data().isEmpty());
    }
};
QTEST_MAIN(GuiTests)
#include "gui_tests.moc"
