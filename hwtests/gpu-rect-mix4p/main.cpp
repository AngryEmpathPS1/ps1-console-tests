/*
 * gpu/gpu-rect-mix4p - hwtests/gpu-rect-mix4 FOR THE PAL CRYSTAL (the GPU session, 2026-12-01): the same program, its lock
 * wrapping at 2,172 cycles, the SCPH-7502's line in the NTSC video mode the test sets (3,413 ticks of its 53.2 MHz clock), where
 * the NTSC consoles' is 2,153. Its 90 starts are the same counts of Timer 0 since hblank's reset. Nothing else differs; see
 * ../gpu-rect-mix4/main.cpp for what it measures and how to read it.
 */
#define LOCK_LINE_S "2172"
#define TEST_NAME "gpu/gpu-rect-mix4p"
#include "../gpu-rect-mix4/main.cpp"
