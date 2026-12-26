# The Pico TAS player's toolchain (2026-10-02): Ubuntu's ARM cross-compiler and CMake for the firmware; clang and lld
# for the same controller logic built to WebAssembly (tools/picotest.js runs it in the emulator's controller port);
# Raspberry Pi's Pico SDK and picotool (UF2 files, and the RP2350's image blocks).
# tools/picobuild.js makes it when it is missing (a build context with no spaces in its path):
#   docker build -t psx-pico-build -f Dockerfile .
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      cmake make ninja-build python3 git ca-certificates build-essential pkg-config libusb-1.0-0-dev \
      gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib clang lld \
 && rm -rf /var/lib/apt/lists/*
# TinyUSB (the SDK's USB device stack, a submodule the shallow clone leaves out): the serial bridge, pico-serial/ (2026-10-19)
RUN git clone --depth 1 --branch 2.1.1 https://github.com/raspberrypi/pico-sdk /opt/pico-sdk \
 && git -C /opt/pico-sdk submodule update --init --depth 1 lib/tinyusb
# The Pico 2 W's radio and lwIP (the SDK's submodules): the serial bridge on WiFi, pico-serial/wifi.c (2026-11-02)
RUN git -C /opt/pico-sdk submodule update --init --depth 1 lib/cyw43-driver lib/lwip
RUN git clone --depth 1 --branch 2.1.1 https://github.com/raspberrypi/picotool /opt/picotool-src \
 && cmake -S /opt/picotool-src -B /opt/picotool-build -DPICO_SDK_PATH=/opt/pico-sdk -DCMAKE_INSTALL_PREFIX=/opt/picotool \
 && cmake --build /opt/picotool-build -j8 && cmake --install /opt/picotool-build
ENV PICO_SDK_PATH=/opt/pico-sdk picotool_DIR=/opt/picotool/lib/cmake/picotool
