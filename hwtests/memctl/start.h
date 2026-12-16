// hwtests/memctl/start.h (cold-io, 2026-12-15): the nine memory-control words (1F801000h-1F801020h) as the test found them, printed
// once at its start as `MEMCTRL <9 words>`. The runner restores the words it found at its own entry before every test
// (hwtests/runner restoreKernel), so a console keeps what the last program wrote - the SCPH-7502 kept a CD program's COM_DELAY 132Ch
// where the BIOS boot leaves 31125h, and every CD / SPU / EXP2 row of hwtests/bus-mcs moved with it (STATUS "v0.377.474").
// hwrunner --emu takes these words as the reference's start (main's call, 2026-12-15).
#pragma once
static void __attribute__((noinline)) printMemCtrlStart(void) {
    volatile unsigned *m = (volatile unsigned *)0xBF801000;
    unsigned w[9];
    for (int i = 0; i < 9; i++) w[i] = m[i];
    printf("MEMCTRL %08X %08X %08X %08X %08X %08X %08X %08X %08X\n", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]);
}
