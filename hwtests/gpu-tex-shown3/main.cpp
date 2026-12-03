/*
 * gpu/gpu-tex-shown3 - 40 WARM (every texel cached) 4-BIT QUADS AND SINGLE TRIANGLES ON SHOWN LINES, shapes from a third seed (the GPU
 * session, 2026-12-03): the fresh rows for the write walk (experiments/gpureach/tq7models.js W5). 36 starts across the line
 * each; about half are marked hb by the seed (the check rows, split in the source). See ../gpu-tq-pair1/main.cpp (SHOWN3, SHOWN,
 * ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define SHOWN 1
#define SHOWN3 1
#define TEST_NAME "gpu/gpu-tex-shown3"
#include "../gpu-tq-pair1/main.cpp"
