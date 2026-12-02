/*
 * gpu/gpu-tex-win1 - ONE TEXEL FETCH, STARTED EVERY 2 CYCLES ACROSS THE LINE (the GPU session, 2026-12-02; main's order after
 * gpu-tex-shown1: both extremes are ruled out on consoles - a polygon is neither held for a whole display window nor served by
 * an average - so measure the placement directly). Four of the smallest quads on shown lines, 1,077 starts 2 cycles apart each
 * (one whole line): where a single fetch is held and where it runs on. The lock, the D search, the cal rows and the packed
 * layout are gpu-tq-pair2's: see ../gpu-tq-pair1/main.cpp (WIN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-tex-win1"
#include "../gpu-tq-pair1/main.cpp"
