/*
 * gpu/gpu-tex-win4 - WHEN DOES A CACHED DRAW START TO PAY THE DISPLAY? (the GPU session, 2026-12-02.) hwtests/gpu-tex-win1's one-row
 * quad pays nothing at any start; gpu-tex-win2's 32 x 16 pays a whole window where one meets its end. Four warm 4-bit quads
 * between them - 8 x 2, 8 x 8, 32 x 2, 32 x 6 - 1,077 starts 2 cycles apart each on shown lines. See ../gpu-tq-pair1/main.cpp
 * (WIN4, WIN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define WIN4 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-tex-win4"
#include "../gpu-tq-pair1/main.cpp"
