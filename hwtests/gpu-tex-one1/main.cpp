/*
 * gpu/gpu-tex-one1 - ONE TEXTURED QUAD AFTER GP0(01h), A FACTOR AT A TIME (the GPU session, 2026-12-02; main's step 2 after
 * gpu-tq-pair2: on four consoles a single textured polygon after GP0(01h) was already 10-13 cycles off, before any queueing).
 * From the base 4-bit 32 x 16: its rows (1, 2, 3, 4, 8, 16, 32, 64), its width (8 .. 128), its depth (8, 15 bits), minified,
 * warm (its twin drawn first) and its words a load apart instead of back to back. The lock, the D search, the cal rows and the
 * packed layout are gpu-tq-pair2's: see ../gpu-tq-pair1/main.cpp (ONE, PACK). The rows marked hb are held back.
 */
#define PACK 1
#define ONE 1
#define TEST_NAME "gpu/gpu-tex-one1"
#include "../gpu-tq-pair1/main.cpp"
