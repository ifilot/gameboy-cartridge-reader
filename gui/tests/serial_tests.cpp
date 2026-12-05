#include <QtTest>
#include "serial_interface.h"
#include "cartridgejob.h"
#include "mainwindow.h"
#include "applicationlog.h"
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QFile>
#include <pty.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

// A PTY exercises the real QSerialPort transport without a cartridge or mocked serial API.
class Firmware {
public:
    int master = -1, slave = -1;
    QString name;
    std::atomic<bool> stop{false};
    std::atomic<bool> bad_echo{false}, short_header{false}, diagnostic{false};
    std::atomic<int> status{0}, delay_ms{0};
    std::thread thread;
    std::mutex mutex;
    QList<QByteArray> commands;
    QByteArray memory = QByteArray(65536, '\xff');
    std::function<void(const QByteArray&)> observer;
    Firmware() {
        char path[128];
        if (openpty(&master, &slave, path, nullptr, nullptr)) qFatal("openpty failed");
        name = QString::fromLocal8Bit(path);
        thread = std::thread([this] { serve(); });
    }
    ~Firmware() {
        stop = true;
        if (thread.joinable()) thread.join();
        close(master); close(slave);
    }
    QList<QByteArray> captured() { std::lock_guard lock(mutex); return commands; }
    void send(const QByteArray& bytes) {
        // Fragment frames, including echoes, to exercise exact-length reads.
        for (qsizetype i = 0; i < bytes.size() && !stop; i += 17) {
            const auto part = bytes.mid(i, 17);
            qsizetype offset = 0;
            while (offset < part.size() && !stop) {
                const auto count = ::write(master, part.constData() + offset, size_t(part.size() - offset));
                if (count <= 0) return;
                offset += count;
            }
        }
    }
    void serve() {
        QByteArray input;
        QByteArray pending;
        int remaining = 0;
        while (!stop) {
            pollfd descriptor{master, POLLIN, 0};
            if (::poll(&descriptor, 1, 20) <= 0) continue;
            char block[8192];
            const auto length = ::read(master, block, sizeof(block));
            if (length <= 0) continue;
            input.append(block, length);
            while (!stop) {
                if (remaining) {
                    if (input.size() < remaining) break;
                    const auto data = input.first(remaining);
                    input.remove(0, remaining);
                    if (pending.startsWith("WRST")) {
                        const int address = pending.mid(4).toInt(nullptr, 16);
                        memory.replace(address, remaining, data);
                    } else {
                        const int address = pending == "RMWR4kB0" ? 0xb000 : 0xa000;
                        memory.replace(address, remaining, data);
                    }
                    remaining = 0;
                }
                if (input.size() < 8) break;
                const auto command = input.first(8);
                input.remove(0, 8);
                { std::lock_guard lock(mutex); commands.append(command); }
                if (observer) observer(command);
                if (delay_ms) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms.load()));
                send(bad_echo ? QByteArray("BADECHO!") : command);
                if (bad_echo) continue;
                if (command == "READINFO") send(QByteArray("GBCR-AVR-V3.0.0\0", 16));
                else if (command == "COMPTIME") send(QByteArray("Nov  4 2026\0\0\0\0\0", 16) + QByteArray("21:30:00\0\0\0\0\0\0\0\0", 16));
                else if (command == "STATUS00") { QByteArray reply; reply.append(char(status.load())); reply.append(char(diagnostic.load())); send(reply); }
                else if (command == "READHDR0") send(memory.first(short_header ? 32 : 0x150));
                else if (command == "DEVIDSST") send(QByteArray::fromHex("bfb5"));
                else if (command.startsWith("RDBK")) send(memory.mid(command.mid(4).toInt(nullptr, 16), 4096));
                else if (command.startsWith("ESST")) {
                    memory.replace(command.mid(4).toInt(nullptr, 16), 4096, QByteArray(4096, '\xff'));
                    send(QByteArray::fromHex("0001"));
                } else if (command.startsWith("WRST")) { pending = command; remaining = 256; }
                else if (command.startsWith("RMWR")) { pending = command; remaining = command == "RMWR2k00" ? 2048 : 4096; }
            }
        }
    }
};

class SerialTests : public QObject {
    Q_OBJECT
private slots:
    void connection_and_header_drive_action_state() {
        Firmware device;
        QFile fixture(":/assets/roms/flappybird.gb");
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        device.memory = fixture.readAll().leftJustified(65536, '\0');
        device.memory.replace(0x134, 16, QByteArray("TEST CART").leftJustified(16, '\0'));
        uint8_t checksum = 0;
        for (int i = 0x134; i <= 0x14c; ++i) checksum -= uint8_t(device.memory[i]) + 1;
        device.memory[0x14d] = char(checksum);
        ApplicationLog log;
        MainWindow window(log);
        auto* ports = window.findChild<QComboBox*>("serialPorts");
        ports->addItem("Simulated GBCR", device.name);
        ports->setItemData(ports->count() - 1, 115200, Qt::UserRole + 1);
        ports->setCurrentIndex(ports->count() - 1);
        auto* connect_button = window.findChild<QPushButton*>("connectReader");
        connect_button->click();
        QTRY_COMPARE(connect_button->text(), QString("Disconnect"));
        auto* backup = window.findChild<QPushButton*>("backupRom");
        QVERIFY(!backup->isEnabled());
        window.findChild<QPushButton*>("readHeader")->click();
        QTRY_VERIFY(backup->isEnabled());
        QCOMPARE(window.findChild<QLabel*>("cartridgeField0")->text(), QString("TEST CART"));
        QVERIFY(!window.findChild<QPushButton*>("backupSave")->isEnabled());
        QCOMPARE(window.findChild<QLabel*>("cartridgeField6")->text(), QString("Valid"));
        QCOMPARE(window.findChild<QLabel*>("cartridgeField7")->text(), QString("Valid"));
        if (qEnvironmentVariableIsSet("GBCR_CAPTURE_DIR"))
            window.grab().save(qEnvironmentVariable("GBCR_CAPTURE_DIR") + "/connected.png");
        connect_button->click();
        QVERIFY(!backup->isEnabled());
        QCOMPARE(window.findChild<QLabel*>("cartridgeField0")->text(), QString::fromUtf8("—"));
    }
    void fragmented_frames_and_unsigned_chip_id() {
        Firmware device;
        SerialInterface serial(device.name.toStdString(), 115200, 500);
        serial.open_port();
        QCOMPARE(serial.get_board_info(), std::string("GBCR-AVR-V3.0.0"));
        QCOMPARE(serial.get_compile_time(), std::string("Nov  4 2026 21:30:00"));
        QCOMPARE(serial.get_chip_id(), uint16_t(0xbfb5));
        QCOMPARE(serial.read_header().size(), 336);
        QCOMPARE(serial.read_sector(15).size(), 4096);
        QVERIFY_EXCEPTION_THROWN(serial.read_sector(16), std::runtime_error);
    }
    void bad_echo_is_not_retried() {
        Firmware device;
        device.bad_echo = true;
        SerialInterface serial(device.name.toStdString(), 115200, 150);
        serial.open_port();
        QVERIFY_EXCEPTION_THROWN(serial.get_board_info(), std::runtime_error);
        QCOMPARE(device.captured().size(), 1);
    }
    void incomplete_response_has_a_deadline() {
        Firmware device;
        device.short_header = true;
        SerialInterface serial(device.name.toStdString(), 115200, 150);
        serial.open_port();
        QElapsedTimer elapsed; elapsed.start();
        QVERIFY_EXCEPTION_THROWN(serial.read_header(), std::runtime_error);
        QVERIFY(elapsed.elapsed() < 1000);
    }
    void diagnostic_firmware_is_rejected() {
        Firmware device;
        device.diagnostic = true;
        SerialInterface serial(device.name.toStdString(), 115200, 500);
        serial.open_port();
        QVERIFY_EXCEPTION_THROWN(serial.get_board_info(), std::runtime_error);
    }
    void mapper_registers_keep_high_bank_bits() {
        Firmware device;
        SerialInterface serial(device.name.toStdString(), 115200, 500);
        serial.open_port();
        serial.change_rom_bank(0x100, 5);
        auto commands = device.captured();
        QCOMPARE(commands[0], QByteArray("WR210000"));
        QCOMPARE(commands[1], QByteArray("WR300001"));
        serial.change_rom_bank(0x20, 1);
        commands = device.captured();
        QCOMPARE(commands[2], QByteArray("WR600001"));
        QCOMPARE(commands[3], QByteArray("WR400001"));
        QCOMPARE(commands[4], QByteArray("WR210001"));
    }
    void flash_status_failure_stops_programming() {
        Firmware device;
        SerialInterface serial(device.name.toStdString(), 115200, 500);
        serial.open_port(); serial.get_board_info();
        device.status = 5;
        QVERIFY_EXCEPTION_THROWN(serial.burn_block(0, QByteArray(256, '\0')), std::runtime_error);
        const auto commands = device.captured();
        QCOMPARE(commands.last(), QByteArray("STATUS00"));
        QCOMPARE(commands.count("WRST0000"), 1);
    }
    void full_flash_is_verified() {
        Firmware device;
        CartridgeRequest request;
        request.port = device.name;
        request.task = CartridgeRequest::Task::FlashRom;
        request.payload.resize(32768);
        for (int i = 0; i < request.payload.size(); ++i) request.payload[i] = char(i);
        CartridgeJob job(request);
        job.start(); QVERIFY(job.wait(10000));
        QVERIFY2(job.error().isEmpty(), qPrintable(job.error()));
        QCOMPARE(device.memory.first(32768), request.payload);
        const auto commands = device.captured();
        QCOMPARE(commands.count("DEVIDSST"), 1);
        QCOMPARE(commands.count("RDBK7000"), 1);
    }
    void save_restore_reads_back_and_disables_ram() {
        Firmware device;
        CartridgeRequest request;
        request.port = device.name;
        request.task = CartridgeRequest::Task::RestoreSave;
        request.ram_kib = 8; request.ram_banks = 1;
        request.payload = QByteArray(8192, '\x5a');
        CartridgeJob job(request);
        job.start(); QVERIFY(job.wait(10000));
        QVERIFY2(job.error().isEmpty(), qPrintable(job.error()));
        QCOMPARE(device.memory.mid(0xa000, 8192), request.payload);
        const auto commands = device.captured();
        QVERIFY(commands.contains("RDBKa000"));
        QVERIFY(commands.contains("RDBKb000"));
        QCOMPARE(commands.last(), QByteArray("RAMOFF00"));
    }
    void restore_verification_failure_stops_and_disables_ram() {
        Firmware device;
        device.observer = [&](const QByteArray& command) { if (command == "RDBKa000") device.memory[0xa000] = 0; };
        CartridgeRequest request;
        request.port = device.name;
        request.task = CartridgeRequest::Task::RestoreSave;
        request.ram_kib = 8; request.ram_banks = 1;
        request.payload = QByteArray(8192, '\x5a');
        CartridgeJob job(request);
        job.start(); QVERIFY(job.wait(5000));
        QVERIFY(!job.error().isEmpty());
        const auto commands = device.captured();
        QVERIFY(!commands.contains("RMWR4kB0"));
        QCOMPARE(commands.last(), QByteArray("RAMOFF00"));
    }
    void cancellation_closes_at_a_block_boundary() {
        Firmware device;
        CartridgeRequest request;
        request.port = device.name;
        request.task = CartridgeRequest::Task::BackupRom;
        CartridgeJob job(request);
        device.observer = [&](const QByteArray& command) { if (command.startsWith("RDBK")) job.requestInterruption(); };
        job.start(); QVERIFY(job.wait(5000));
        QVERIFY(job.cancelled());
        QVERIFY(job.data().isEmpty());
        QVERIFY(job.error().isEmpty());
    }
};
QTEST_MAIN(SerialTests)
#include "serial_tests.moc"
