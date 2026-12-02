/*
 * gpu/gpu-tex-win3 - hwtests/gpu-tex-win1's MAP FOR AN 8-BIT CLUT'S LOAD (the GPU session, 2026-12-02): the 8-bit 8 x 1 quad after
 * GP0(01h) and the 4-bit one beside it, 1,077 starts 2 cycles apart each on shown lines. A 4-bit load (25 cycles) is held by
 * a window still going where it starts; an 8-bit one (272) is held somewhere else in it - once, not at each window it meets.
 * See ../gpu-tq-pair1/main.cpp (WIN3, WIN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define WIN3 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-tex-win3"
#include "../gpu-tq-pair1/main.cpp"
