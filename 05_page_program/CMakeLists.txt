cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/pico_sdk_import.cmake)

project(page_program C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(page_program main.c)

target_link_libraries(page_program
    pico_stdlib
    hardware_flash
    hardware_sync
)

pico_enable_stdio_usb(page_program 1)
pico_enable_stdio_uart(page_program 1)

pico_set_binary_type(page_program no_flash)

pico_add_extra_outputs(page_program)