# pico-sync: the AV rig's "Pico B" - eight consoles' VSync and flash edges and Pico A's SYNC, stamped (see main.c). Built in Docker
# (The target is pico_avsync: the SDK has a library of its own called pico_sync.)
# by tools/picosyncbuild.js with pico-tas's image, for the Pico 2 and the Pico 2 W.
cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(pico_avsync C CXX ASM)
pico_sdk_init()
add_executable(pico_avsync main.c usb_descriptors.c)
target_include_directories(pico_avsync PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_compile_options(pico_avsync PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(pico_avsync pico_stdlib pico_unique_id hardware_irq hardware_pwm hardware_sync tinyusb_device tinyusb_board)
pico_enable_stdio_usb(pico_avsync 0)
pico_enable_stdio_uart(pico_avsync 0)
pico_add_extra_outputs(pico_avsync)
