cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/pico_sdk_import.cmake)

project(status_reg C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(status_reg main.c)

target_link_libraries(status_reg
    pico_stdlib
    hardware_flash
    hardware_sync
)

pico_enable_stdio_usb(status_reg 1)
pico_enable_stdio_uart(status_reg 1)

pico_set_binary_type(status_reg no_flash)

pico_add_extra_outputs(status_reg)