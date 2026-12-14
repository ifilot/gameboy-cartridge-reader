cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(universal_power C CXX ASM)
pico_sdk_init()
add_executable(universal_power main.c)
target_link_libraries(universal_power pico_stdlib)
pico_enable_stdio_uart(universal_power 0)
pico_enable_stdio_usb(universal_power 1)
target_compile_definitions(universal_power PRIVATE
    PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0
    PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=0)
pico_add_extra_outputs(universal_power)
