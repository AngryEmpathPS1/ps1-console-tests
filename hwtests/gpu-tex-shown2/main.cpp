/*
 * gpu/gpu-tex-shown2 - hwtests/gpu-tex-shown1 WITH ANOTHER SEED AND ONLY PALETTISED QUADS AFTER GP0(01h) (the GPU session, 2026-12-02):
 * 32 single quads on shown lines, 4 and 8 bits, each loading its CLUT - the rows a rule for the CLUT's load can move (C2). About
 * half are marked hb by the seed: the check rows, split in the source. See ../gpu-tq-pair1/main.cpp (SHOWN2, SHOWN, ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define SHOWN 1
#define SHOWN2 1
#define TEST_NAME "gpu/gpu-tex-shown2"
#include "../gpu-tq-pair1/main.cpp"
