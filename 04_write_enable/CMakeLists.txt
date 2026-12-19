cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/pico_sdk_import.cmake)

project(write_enable C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(write_enable main.c)

target_link_libraries(write_enable
    pico_stdlib
    hardware_flash
    hardware_sync
)

pico_enable_stdio_usb(write_enable 1)
pico_enable_stdio_uart(write_enable 1)

pico_set_binary_type(write_enable no_flash)

pico_add_extra_outputs(write_enable)