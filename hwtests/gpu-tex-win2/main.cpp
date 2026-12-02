/*
 * gpu/gpu-tex-win2 - hwtests/gpu-tex-win1's MAP FOR LONGER DRAWS (the GPU session, 2026-12-02): win1 found the display holds a
 * polygon's CLUT load, window by window, and a one-row quad's drawing not at all. Four 500-1,900-cycle quads with the CLUT
 * already in, 1,077 starts 2 cycles apart each: where a longer draw is held and by how much. See ../gpu-tq-pair1/main.cpp
 * (WIN2, WIN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define WIN2 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-tex-win2"
#include "../gpu-tq-pair1/main.cpp"
