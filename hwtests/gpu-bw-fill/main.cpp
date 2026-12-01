/*
 * gpu/gpu-bw-fill - ps1-tests gpu/bandwidth's FillScreen ROW BY ITS DrawPrim's OWN STEPS, A MARK AT EVERY FILL'S END (the GPU
 * session, 2026-12-01).
 *
 * WHY. With land_fillwin (v0.377.392) a fill 320 x 240 alone is the consoles' to 4 cycles from locked starts (hwtests/
 * gpu-rect-mix3), yet gpu/bandwidth's row of 400 reads 1,217-1,218 hblanks where the consoles read 1,212-1,214: ~21 cycles a fill.
 * So it is in what is around each fill in the row - the next one's words waiting behind it, where bit 28 comes back - and
 * hwtests/gpu-bw-row found exactly that for the flat rectangle (land_rect28).
 *
 * WHAT IT DOES. hwtests/gpu-bw-row with the fill 320 x 240 (GP0(02h), three words) as its first shape: the row of 400 with
 * interrupts off and on, Timer 1 counting hblanks as the test does, Timer 2 read each time bit 28 comes back; the flat
 * rectangle's row behind it as in gpu-bw-row. "E" is one alone, ~30 lines into the frame, to bit 26.
 *
 * READ IT LIKE THIS. The fill rows' marks are whole (a fill is 6,0xx-6,5xx cycles): a fill's period in the row against one
 * alone, and where in the frame the long ones are. No assertions. See ../gpu-bw-row/main.cpp.
 */
#define BW_FILL 1
#define TEST_NAME "gpu/gpu-bw-fill"
#include "../gpu-bw-row/main.cpp"
