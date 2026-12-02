/*
 * gpu/gpu-tq-pair2 - hwtests/gpu-tq-pair1 WITH ITS TIMED CODE PACKED IN ONE 4 KB BLOCK (the GPU session, 2026-12-02; main's order
 * after pair1's cal rows: the P-alone rows ran through cache refills). The rows, the lock and the numbers' meaning are pair1's;
 * see ../gpu-tq-pair1/main.cpp (PACK) for what changed and why. It prints the block's address and size.
 */
#define PACK 1
#define TEST_NAME "gpu/gpu-tq-pair2"
#include "../gpu-tq-pair1/main.cpp"
