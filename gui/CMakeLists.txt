cmake_minimum_required(VERSION 3.21)
project(gbcr LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets SerialPort)

execute_process(COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE GIT_HASH OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git diff --quiet HEAD -- .
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" RESULT_VARIABLE GUI_DIRTY ERROR_QUIET)
if(GUI_DIRTY EQUAL 1)
    string(APPEND GIT_HASH "-dirty")
endif()
if(NOT GIT_HASH)
    set(GIT_HASH "unknown")
endif()

add_library(gbcr_core STATIC
    src/applicationlog.cpp src/cartridgejob.cpp src/gameboydata.cpp src/serial_interface.cpp)
target_include_directories(gbcr_core PUBLIC src)
target_link_libraries(gbcr_core PUBLIC Qt6::Core Qt6::SerialPort)
add_library(gbcr_widgets STATIC src/mainwindow.cpp src/logwindow.cpp src/gameboycamera.cpp src/uistyle.cpp)
target_link_libraries(gbcr_widgets PUBLIC gbcr_core Qt6::Widgets)
target_compile_definitions(gbcr_widgets PRIVATE GIT_HASH="${GIT_HASH}")
add_executable(gbcr WIN32 MACOSX_BUNDLE src/main.cpp resources.qrc)
target_link_libraries(gbcr PRIVATE gbcr_widgets)
if(WIN32)
    target_sources(gbcr PRIVATE app.rc)
endif()

foreach(target gbcr_core gbcr_widgets)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic>
        $<$<CXX_COMPILER_ID:MSVC>:/W4>)
endforeach()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(gbcr_tests tests/gui_tests.cpp resources.qrc)
    target_link_libraries(gbcr_tests PRIVATE gbcr_widgets Qt6::Test)
    add_test(NAME gui COMMAND gbcr_tests)
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    if(UNIX AND NOT APPLE)
        add_executable(serial_tests tests/serial_tests.cpp resources.qrc)
        target_link_libraries(serial_tests PRIVATE gbcr_widgets Qt6::Test util)
        add_test(NAME serial COMMAND serial_tests)
        set_tests_properties(serial PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()
