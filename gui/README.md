# GBCR desktop GUI

GBCR 2.0 uses Qt 6.4 or newer and C++17. It supports the existing eight-byte
reader protocol and uses firmware 3's status extension when available. Qt 5
is no longer a supported build dependency.

## Build and run

On Ubuntu/WSL:

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev libqt6serialport6-dev
cmake -S gui -B build/gui-qt6-linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/gui-qt6-linux --parallel 4
ctest --test-dir build/gui-qt6-linux --output-on-failure
./build/gui-qt6-linux/gbcr
```

Choose a fresh build directory when moving from Qt 5. Qt Creator can open
`gui/CMakeLists.txt`; the updated qmake project remains an alternative.

For a portable Windows build, open **MSYS2 MINGW64** and install matching tools:

```sh
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake \
    mingw-w64-x86_64-ninja mingw-w64-x86_64-qt6-base \
    mingw-w64-x86_64-qt6-serialport mingw-w64-x86_64-python
cd /d/PROGRAMMING/KiCAD/gameboy-cartridge-reader
bash gui/tools/build-windows.sh
```

UCRT64 also works with corresponding `mingw-w64-ucrt-x86_64-*` packages; do not
mix Qt/compiler packages from the two environments. The script builds, runs
Windows GUI tests, deploys Qt plugins and recursively copies imported runtime
DLLs. Extract `build/gbcr-qt6-win64.zip` and run `gbcr-qt6-win64/gbcr.exe` with
all accompanying files. MSYS2 is not needed to run the distribution.

CI builds/tests on Linux and Windows, using Qt 6.8.3/MSVC2022 for the Windows
installer. Installer metadata derives its version from `src/config.h` and Qt
Installer Framework is located through PATH. Release artifacts remain
`gbcr-installer-win64.exe` and a portable ZIP.

## Workflow

1. Connect the GBCR and select **Refresh**, then **Connect**. The application
   checks the firmware identity before enabling cartridge actions. Devices
   sharing the Arduino/FTDI USB IDs are not trusted by ID alone.
2. Select **Read cartridge**. This reads metadata without a full ROM dump.
3. Back up the ROM or save. ROM checksum validation follows a complete dump.
   Save restoration requires an exact-length file and reads back the restored
   data. Files are committed atomically; failed writes are reported.
4. Use **Writable cartridge** for exact 32 KiB ROM images or bundled homebrew.
   Writing asks before erasing and verifies every ROM byte afterwards.
5. **Cancel** stops at a block boundary. Cancelled/failed writes may leave
   partial cartridge contents. Closing is blocked while a job runs; forced
   application shutdown joins the interrupted worker.

Game Boy Camera photos remain available through **File → Open Game Boy Camera
save…**. This requires a complete 128 KiB save; export honors **No** when asked
about overwriting an existing image and reports failed output writes.

**Help → Debug log** (F2) offers a live, timestamped Unicode log with search,
severity filtering, copy, UTF-8 export, clear and optional follow. Only the
latest 5,000 entries are retained; hidden viewers do not continually rerender.
**About GBCR** includes Qt/runtime/build/platform/reader information and a
**Copy diagnostics** button for support.

Firmware 3 errors stop an operation instead of silently continuing after a
failed flash erase/program. The USB-only diagnostic image is identified and
explained in the connection error. Firmware 2 remains compatible but lacks
per-operation status/completion responses; ROM/save read-back remains the
independent integrity check. The default serial deadline is 3 seconds per
read/write phase, with no automatic replay of potentially destructive commands.
After a framing failure the client closes the port instead of sending cleanup
bytes that could be mistaken for a pending binary payload.

Standard ROM-only, MBC1, MBC2, MBC3 and MBC5 ROM banking is implemented. MBC1
banks 20/40/60 use its lower address window, and MBC5 retains its ninth bank bit.
MBC1M multicarts, MMM01, MBC6/7, RTC backup, MBC2 internal save RAM and unusual
ROM-size codes 52..54 are outside this implementation. Unknown mapper families
do not enable backup/restore actions. The Camera uses its compatible ROM/RAM
banking path; camera capture registers are not controlled by this application.

## Architecture and comment audit

Scope: all GUI production sources, build/packaging scripts, and new tests;
firmware/vendor code and PCB changes were excluded. The repository contains no
applicable `AGENTS.md` or existing GUI documentation policy. The
architecture-simplifier Refactor workflow and commenting-auditor Fix workflow
were applied to this migration. Findings below refer to the pre-migration
baseline `679cdd1`; fixes are in the current sources.

| Priority | Verified finding and baseline evidence | Applied change |
| --- | --- | --- |
| High | Worker exceptions escaped `run()`; result handlers destroyed QThreads before joining (`mainwindow.cpp:656`, `991`); closing did not protect running workers (`:59`). | One `CartridgeJob` catches failures, owns a thread-local serial client, and publishes results after `finished()`/`wait()`. Shutdown requests interruption and joins. |
| High | `serial_interface.cpp:373` retried requests indefinitely, consumed all buffered bytes (`:356`, `383`), and ignored port-open failure. | Fixed-length echo/response reads, explicit open checks, bounded phases, no blind replay, and framing-aware cleanup. |
| High | MBC5 bank IDs narrowed to eight bits (`serial_interface.cpp:167`); 2 MiB ROM count was 125 and 64 KiB RAM count was 64 (`gameboydata.h`, bank tables). | Preserve the ninth MBC5 bit; correct counts to 128 ROM banks / 8 RAM banks; bound RAM metadata lookups and reset unknown mapper state. |
| High | File-size checks divided by 1024 (`mainwindow.cpp:784`, `858`), accepting oversized payloads; backup writes ignored errors (`:659`, `732`). | Exact-byte validation before loading/dispatch; atomic checked backup/export writes; restored-save and flashed-ROM read-back. |
| High | The old host ignored firmware 3 flash status and decoded SST IDs using signed-byte arithmetic (`serial_interface.cpp`, erase/burn/ID methods). | Query completion/status for firmware 3+, reject error sentinels, and decode unsigned ID bytes directly. |
| Medium | Qt message handler appended to an unbounded shared QStringList from worker threads (`main.cpp:36`, `49`); the GUI read it unsynchronized. | Mutex-protected, bounded application log; queued, coalesced snapshot rendering. |
| Medium | Camera palette initially had no selection; selecting No could still overwrite a file (`gameboycamera.cpp`, constructor/export loops). | Initialize/validate palette selection, centralize the two export loops, and honor overwrite decisions. |
| Minor (comments) | Comments described RAM workers as ROM readers, claimed AT28C256-only flashing, promised byte counts for string-returning metadata methods, or documented nonexistent APIs. | Remove obsolete worker APIs; document current threading, ownership, units, bounds, errors and status contracts at declarations. |

Production dependencies are acyclic: `gbcr` → `gbcr_widgets` → `gbcr_core` →
Qt Core/SerialPort; the widgets target additionally uses Qt Widgets.
`MainWindow` owns workflow/action state, `CartridgeJob` owns one exclusive
background operation, `SerialInterface` owns framing/serial resources,
`GameboyData` owns metadata tables, and `ApplicationLog`/`LogWindow` separate
capture from presentation. The single process-wide Qt logging callback is
installed with explicit application lifetime and synchronized teardown.

Measured by counting production classes/source files in CMake: five worker
classes (one base plus four subclasses) became one; production translation
units decreased from 11 to 8. The new two library targets allow tests to reuse
production code without a fake serial interface or a second implementation.
No public plugin/strategy/manager layers were added.

Change locality: wire-format/status changes affect `SerialInterface` and its
PTY tests; operation sequencing affects `CartridgeJob`; presentation/action
state affects `MainWindow`; log formatting/filtering stays in
`ApplicationLog`/`LogWindow`. A new operation normally needs the job enum/run
branch plus its UI entry, without another thread class and ownership path.
The tradeoff is a larger operation switch, kept local to one reader workflow.

C++17 and existing source license notices are retained. New/rewritten API
comments use Doxygen at declarations and describe caller contracts; redundant
out-of-line narration and stale disabled implementations were removed. No
Doxygen generation or unrelated firmware documentation changes were introduced.

## Verification and limits

The QtTest suites cover concurrent/bounded logging, filtering/clear, disconnected
controls, About diagnostics, metadata bounds/counts, malformed camera saves,
worker failure reporting, connection/header action transitions, fragmented and
coalesced serial frames, response deadlines, wrong echoes, diagnostic firmware,
MBC register writes, firmware failure status, complete ROM programming/read-back,
save restore/read-back failure, and cancellation. Linux uses a pseudo-terminal
reader emulator with the real QSerialPort implementation. Windows runs the
portable GUI/core tests; PTY tests are Linux-only.

Local validation commands included:

```sh
cmake --build build/gui-qt6-linux --parallel 4
ctest --test-dir build/gui-qt6-linux --output-on-failure
# Separate Debug build with -fsanitize=address,undefined -fno-omit-frame-pointer:
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/gui-qt6-asan --output-on-failure
# In MSYS2 MINGW64:
bash gui/tools/build-windows.sh
```

Both Linux suites and the Windows suite passed. The Linux address/undefined
behavior sanitizer suites passed with leak detection disabled because the
sandbox uses process tracing. The alternative qmake build also compiled.
Rendered installer XML versions were checked against `PROGRAM_VERSION`.

Linux Qt 6.4 and Windows MSYS2 Qt 6 builds/tests were run locally. Main/About/log
views were inspected from rendered screenshots. The portable Windows binary is
smoke-tested with a system-only PATH. These checks do not verify physical
cartridge read/write timing, unplug behavior, hardware mapper variants, or
Windows installer execution. Repeat a known ROM dump, test-save restore, and
SST erase/program/read-back on expendable contents before a release. The remote
GitHub Actions workflow and installer still need a CI run; they are not implied
by a local MSYS2 build.

Technical references: [Qt blocking serial example](https://doc.qt.io/qt-6/qtserialport-blockingreceiver-example.html),
[Qt message-handler contract](https://doc.qt.io/qt-6/qtlogging.html),
[Qt 6 CMake](https://doc.qt.io/qt-6/cmake-get-started.html),
[MBC1 banking](https://gbdev.io/pandocs/MBC1.html),
[MBC5 banking](https://gbdev.io/pandocs/MBC5.html).
