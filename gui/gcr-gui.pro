QT += core gui widgets serialport
CONFIG += c++17
TARGET = gbcr
TEMPLATE = app
!versionAtLeast(QT_VERSION, 6.4.0): error("GBCR requires Qt 6.4 or newer; CMake is the primary build system.")
INCLUDEPATH += src
DEFINES += GIT_HASH=\\\"unknown\\\"
HEADERS += src/applicationlog.h src/cartridgejob.h src/gameboycamera.h \
           src/gameboydata.h src/logwindow.h src/mainwindow.h src/serial_interface.h src/uistyle.h src/config.h
SOURCES += src/main.cpp src/applicationlog.cpp src/cartridgejob.cpp src/gameboycamera.cpp \
           src/gameboydata.cpp src/logwindow.cpp src/mainwindow.cpp src/serial_interface.cpp src/uistyle.cpp
RESOURCES += resources.qrc
win32: RC_FILE = app.rc
msvc: QMAKE_CXXFLAGS += /utf-8
