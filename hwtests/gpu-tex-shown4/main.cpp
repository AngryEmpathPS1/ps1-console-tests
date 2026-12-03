/*
 * gpu/gpu-tex-shown4 - gpu-tex-shown3 FROM A FOURTH SEED: 40 warm (every texel cached) 4-bit quads and single triangles on shown
 * lines (the GPU session, 2026-12-03): the fresh rows for the write walk with the line's start as a polygon meets it
 * (experiments/gpureach/tq8models.js W7). 36 starts across the line each; about half are marked hb by the seed (the check
 * rows, split in the source). See ../gpu-tq-pair1/main.cpp (SHOWN4, SHOWN3, SHOWN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define SHOWN 1
#define SHOWN3 1
#define SHOWN4 1
#define TEST_NAME "gpu/gpu-tex-shown4"
#include "../gpu-tq-pair1/main.cpp"
