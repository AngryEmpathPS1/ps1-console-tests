/*
 * dma/dma-dicr-ack - DICR's per-channel flags (bits 24-30) acknowledged by a write of 1, one channel at a time, and what the master and
 * channel enables do around them (2026-12-19, the tooling session, for clock-map's owed "two hwtests", from the mutation run's survivor
 * dma-ack-mask, experiments/mutants/: the core's ack mask 7Fh -> 3Fh left bit 30 (DMA6 / OTC) unacknowledgeable and every gate passed).
 *
 * WHAT IT DOES. Interrupts off (I_MASK 0, I_STAT polled), DPCR channels 2 and 6 on. DMA6 is an OTC of 4 words; DMA2 is one word (GP0 NOP)
 * to the GPU. DICR is written as a whole and read back after each step; I_STAT bit 3 (the DMA interrupt) is read beside it:
 *   1  DICR = enables of channel 2 and 6 + master (00C40000h)      the readback of the write
 *   2  DMA6 runs                       flag 30 set, bit 31 up, I_STAT bit 3 raised (the rising edge)
 *   3  I_STAT bit 3 cleared, DMA2 runs flag 26 as well; no new edge, so I_STAT bit 3 stays clear
 *   4  write ack of 30 only            flag 30 clears, flag 26 and bit 31 stay
 *   5  write ack of 26                 both clear, bit 31 down
 *   6  both complete, ONE write acks both (44000000h)
 *   7  a write with no ack bits leaves the flags; 7F000000h with no flags set sets none
 *   8  master off: the flag sets, bit 31 stays down; master on again with the flag kept: the edge raises I_STAT bit 3
 *   9  channel 6's enable off: its completion sets no flag
 *   10 ack of 30 while only flag 26 is up: flag 26 stays
 *   11 bits 6-14 and 0-5 as written; bit 15 forces bit 31 and the interrupt, written back to 0 it clears
 * Every line is a value read back (no timing): a gate compares them with every console's. No assertions.
 *
 * THE RULE (hwtests/README.md): run here first (node tools/hwrunner.js dma-dicr-ack --emu --lock).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define I_MASK 0x1F801074u
#define DPCR   0x1F8010F0u
#define DICR   0x1F8010F4u
#define MADR2  0x1F8010A0u
#define BCR2   0x1F8010A4u
#define CHCR2  0x1F8010A8u
#define MADR6  0x1F8010E0u
#define BCR6   0x1F8010E4u
#define CHCR6  0x1F8010E8u
#define EN     0x00C40000u          /* channel 2 and 6 enables, master */

static volatile uint32_t buf[16] __attribute__((aligned(16)));

/* CHCR's start bit clears, then the completion (flag, interrupt) lands a little later on a GPU transfer: wait for the flag, bounded, so a channel whose
   enable is off costs the whole bound and is read the same on every console */
static void finish(uint32_t chcr, uint32_t flag) { for (int i = 0; i < 20000; i++) if (!(read32(chcr) & 0x01000000u)) break; for (int i = 0; i < 3000; i++) if (read32(DICR) & flag) break; }
static void dma6() { write32(MADR6, (uint32_t)&buf[3] & 0x1FFFFFu); write32(BCR6, 4); write32(CHCR6, 0x11000002u); finish(CHCR6, 0x40000000u); }
static void dma2() { buf[8] = 0; write32(MADR2, (uint32_t)&buf[8] & 0x1FFFFFu); write32(BCR2, 0x00010001u); write32(CHCR2, 0x01000201u); finish(CHCR2, 0x04000000u); }
static void clrI() { write32(I_STAT, ~8u); }
/* the row reads I_STAT bit 3 (raised since the last row) and clears it */
static void show(const char* what) { const uint32_t d = read32(DICR), s = (read32(I_STAT) >> 3) & 1; clrI(); printf("%-44s DICR %08x  I_STAT.3 %d\n", what, (unsigned)d, (int)s); }

int main() {
    printf("\ndma/dma-dicr-ack\n");
    printf("DICR flags 24-30 acknowledged by writing 1, one channel at a time. No assertions.\n\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK), dpcr = read32(DPCR), dicr = read32(DICR);
    write32(I_MASK, 0);
    write32(DPCR, dpcr | (8u << 8) | (8u << 24));        /* bit 11 (channel 2) and bit 27 (channel 6) */
    write32(DICR, 0x7F000000u); clrI();
    write32(0x1F801814u, 0x04000002u);        /* GP1(04h): DMA direction CPU to GPU, which DMA2 needs to run */

    write32(DICR, EN);                       show("1  DICR = 00C40000");
    dma6();                                  show("2  DMA6 done");
    clrI(); dma2();                          show("3  I_STAT.3 cleared, DMA2 done");
    write32(DICR, EN | 0x40000000u);         show("4  ack 30 only");
    write32(DICR, EN | 0x04000000u);         show("5  ack 26");
    clrI(); dma6(); dma2();                  show("6a both done");
    write32(DICR, EN | 0x44000000u);         show("6b ack 30 and 26 in one write");
    dma6(); dma2(); write32(DICR, EN);       show("7a a write with no ack bits");
    write32(DICR, EN | 0x44000000u);         show("7b ack both");
    write32(DICR, 0x7F000000u | EN);         show("7c ack of flags that are not set");
    write32(DICR, 0x00440000u); clrI(); dma6();   show("8a master off, DMA6 done");
    write32(DICR, 0x00C40000u);              show("8b master on, flag kept");
    write32(DICR, EN | 0x7F000000u);         show("8c ack all");
    write32(DICR, 0x00840000u); clrI(); dma6();   show("9  channel 6 enable off, DMA6 done");
    write32(DICR, EN | 0x7F000000u);
    clrI(); dma2(); write32(DICR, EN | 0x40000000u);   show("10 flag 26 up, ack 30");
    write32(DICR, EN | 0x7F000000u);
    write32(DICR, 0x00FF7FFFu);              show("11a 00FF7FFF");
    write32(DICR, 0x00008000u);              show("11b force: bit 15");
    write32(DICR, 0);                        show("11c bit 15 written back to 0");

    write32(DICR, 0x7F000000u); clrI();
    write32(DICR, dicr & 0x00FFFFFFu); write32(DPCR, dpcr); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ndma/dma-dicr-ack: Done.\n");
    for (;;) VSync(0);
}
