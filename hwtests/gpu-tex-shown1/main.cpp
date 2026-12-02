/*
 * gpu/gpu-tex-shown1 - SINGLE QUADS ON SHOWN LINES, textured and flat, shapes from a fixed seed (the GPU session, 2026-12-02; main's
 * order after step 3: the shown lines have the reach - 96% of the games' textured polygons - and the largest error, and a polygon
 * still pays the display an averaged share where rectangles, fills and sprites walk its windows). 40 textured quads and 16 flat
 * ones, 36 starts across the line each; about half are marked hb by the same seed (the check rows, split in the source). The lock,
 * the D search, the cal rows and the packed layout are gpu-tq-pair2's: see ../gpu-tq-pair1/main.cpp (SHOWN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define SHOWN 1
#define TEST_NAME "gpu/gpu-tex-shown1"
#include "../gpu-tq-pair1/main.cpp"
