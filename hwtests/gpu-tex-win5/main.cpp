/*
 * gpu/gpu-tex-win5 - SINGLE WARM TEXTURED TRIANGLES AT 2-CYCLE STARTS (the GPU session, 2026-12-02): hwtests/gpu-tex-win4's quads show
 * the display stalling a cached draw's writing, won back only by time with nothing on the bus - but a quad is two triangles
 * with a wait between them. One triangle's rows lie one after another: 32 x 16, 8 x 8, 64 x 8 and 16 x 32 (GP0(24h), two NOP
 * words first), each behind its twin, 1,077 starts 2 cycles apart on shown lines. See ../gpu-tq-pair1/main.cpp (WIN5, WIN, ONE,
 * PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define WIN5 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-tex-win5"
#include "../gpu-tq-pair1/main.cpp"
