/*
 * gpu/gpu-tq-pair1p - hwtests/gpu-tq-pair1 FOR THE PAL CRYSTAL: its lock wraps at 2,172 cycles, the SCPH-7502 line in this NTSC video mode (the GPU session, 2026-12-01). Nothing else differs; see
 * ../gpu-tq-pair1/main.cpp for what it measures and how to read it.
 */
#define LOCK_LINE_S "2172"
#define TEST_NAME "gpu/gpu-tq-pair1p"
#include "../gpu-tq-pair1/main.cpp"
