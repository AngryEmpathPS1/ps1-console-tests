# pico-tas: a console movie played into a real PlayStation by a Raspberry Pi Pico (see main.c). Built in Docker by
# tools/picobuild.js: -DPICO_BOARD=pico (RP2040), pico2 or pico2_w (RP2350; the W's LED is on GP15, main.c; the W also on WiFi).
cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(psx_tas C CXX ASM)
pico_sdk_init()
add_executable(psx_tas main.c padcore.c servo.c)
pico_generate_pio_header(psx_tas ${CMAKE_CURRENT_LIST_DIR}/psxpad.pio)
target_compile_options(psx_tas PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(psx_tas pico_stdlib pico_multicore hardware_pio hardware_sync hardware_pwm)
# A board with the radio (pico2_w) takes movies over WiFi too (tasnet.c, tasup.c; 2026-11-06), with a USB settings port.
if (PICO_CYW43_SUPPORTED)
  target_sources(psx_tas PRIVATE tasnet.c tasup.c usb_descriptors.c)
  target_include_directories(psx_tas PRIVATE ${CMAKE_CURRENT_LIST_DIR})
  target_compile_definitions(psx_tas PRIVATE PSX_WIFI=1)
  target_link_libraries(psx_tas pico_cyw43_arch_lwip_poll pico_lwip_mdns hardware_flash pico_flash tinyusb_device tinyusb_board pico_unique_id)
  pico_enable_stdio_usb(psx_tas 0)
endif()
pico_add_extra_outputs(psx_tas)
