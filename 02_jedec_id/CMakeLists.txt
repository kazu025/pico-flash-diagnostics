cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/pico_sdk_import.cmake)

project(jedec_id C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(jedec_id main.c)

target_link_libraries(jedec_id
    pico_stdlib
    hardware_flash
    hardware_sync
)

pico_enable_stdio_usb(jedec_id 1)
pico_enable_stdio_uart(jedec_id 1)

pico_set_binary_type(jedec_id no_flash)

pico_add_extra_outputs(jedec_id)