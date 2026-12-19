cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/pico_sdk_import.cmake)

project(ram_exec C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(ram_exec main.c)

target_link_libraries(ram_exec pico_stdlib)

pico_enable_stdio_usb(ram_exec 1)
pico_enable_stdio_uart(ram_exec 1)

pico_set_binary_type(ram_exec no_flash)

pico_add_extra_outputs(ram_exec)