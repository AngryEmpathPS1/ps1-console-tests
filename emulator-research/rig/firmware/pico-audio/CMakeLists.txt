# pico-audio: a Pico 2 and a PCM1808 ADC board as the console's audio capture (see main.c). Built in Docker by
# tools/picoaudiobuild.js with pico-tas's image: -DPICO_BOARD=pico2 (RP2350).
cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(pico_audio C CXX ASM)
pico_sdk_init()
add_executable(pico_audio main.c usb_descriptors.c)
pico_generate_pio_header(pico_audio ${CMAKE_CURRENT_LIST_DIR}/pcm1808.pio)
target_include_directories(pico_audio PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_compile_options(pico_audio PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(pico_audio pico_stdlib pico_unique_id hardware_clocks hardware_dma hardware_pio tinyusb_device tinyusb_board)
pico_enable_stdio_usb(pico_audio 0)
pico_enable_stdio_uart(pico_audio 0)
pico_add_extra_outputs(pico_audio)
