/*
 * spu/spu-oddstart - A KEY-ON FROM AN ODD START ADDRESS (2026-12-18, spu-fuzz; the 7001 scoreboard's r3 900014-8)
 *
 * WHY. r3's 900014-8 shrank on the SCPH-7001 to two ops, a KON of voices 18 and 23 and a read of ENDX's high half, and
 * experiments/spuwgap/endxkon.js / endxkon2.js then read it out: voice 18 (start 291h, pitch 392h) keyed from its ODD start address
 * never sounds on the console (ENVX 0 through 16 samples) and its ENDX bit rises ~6 samples after the KON; rewritten to 290h or 292h
 * it attacks as the core does and ENDX stays clear. The core, DuckStation and mednafen all round the start down to the 16-byte block
 * (current = start & ~1 in 8-byte units) and play it. psx-spx says only "in 8-byte units"; Sony's documents nothing. This test
 * finds the rule: which header an odd start reads, which bytes it plays, and when ENDX rises, against the pitch.
 *
 * WHAT IT DOES. spu-adpcm's frame: interrupts off, main volume 0, Timer 2 on the system clock, voice 1 (volume 0; the capture ring
 * 0800h-0BFFh is before the volume) with ADSR 000Fh / 0000h, keyed on just after SPUSTAT bit 11's falling edge (the ring at index
 * 0). The stream at 1000h (8-byte unit 200h), filter 0 shift 0 (a sample is its nibble x 1000h):
 *   block 0 (1000h)  header 00h, flags F0; nibbles 0-11 = 1; bytes 8 / 9 (what an odd start finds where a header would be) = 00h / B9
 *                    (nibbles 12-15); nibbles 16-27 = 3
 *   block 1 (1010h)  header 00h, flags 00h, nibbles 4
 *   block 2 (1020h)  header 00h, flags 01h (end + mute), nibbles 5;   then silence (flags 00h... the ring shows what played)
 * Repeat address 1000h (and whatever a header's loop-start bit sets). Per case (start 200h or 201h, F0, B9, pitch; H0 / B8 the header
 * byte and the odd half's byte 8 - 00h but in the last eight rows, which ask which of them gives an odd start its shift and filter):
 *   E start pitch F0 B9 H0 B8 : clr endx envx             clr: the first sample whose poll reads ENDX bit 1 clear (the KON taken; the
 *                                                   last case left it set); endx: the first after it that reads it set (-1: not
 *                                                   in 96); envx: ENVX at samples 4 8 12 16 24 32 48
 *   S start pitch F0 B9 H0 B8 : idx : 64 samples          the ring (index 0 = the KON's edge) from its first non-zero sample on (-1: none),
 *                                                   each sample >> 8 in hex (the envelope scales the first few)
 * No assertions. Every wait is bounded. THE RULE: run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>


#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define SAMPLE 768u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }
static uint16_t r16(uint32_t o) { return read16(SPU(o)); }
static void w16(uint32_t o, uint16_t v) { write16(SPU(o), v); }

static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    w16(0x1AA, cnt);
    for (int i = 0; i < 100000 && (r16(0x1AE) & 0x3F) != (cnt & 0x3F); i++) {}
}
static void spuDma(uint32_t spuAddr, uint32_t* ram, int words, bool toSpu) {
    spuMode(0);
    w16(0x1A6, (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)(words / 16) << 16) | 16);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 4000000 && (read32(0x1F8010C8) & 0x01000000); i++) {}
    if (toSpu) idle(100000);
    spuMode(0);
}
static uint32_t edge0() {
    const uint32_t t0 = now();
    while (!(r16(0x1AE) & 0x0800)) { if (now() - t0 > 1536u * SAMPLE) return 0; }
    for (;;) { const uint32_t t = now(); if (!(r16(0x1AE) & 0x0800)) return t; if (t - t0 > 1536u * SAMPLE) return 0; }
}
static void at(uint32_t t0, uint32_t n) { while (now() - t0 < n * SAMPLE) {} }

static uint8_t stream[8 * 16] __attribute__((aligned(16)));
static uint16_t ring[512] __attribute__((aligned(16)));

static void fill(uint8_t* p, int from, int to, int n) { for (int i = from; i < to; i++) { if (i & 1) p[2 + i / 2] |= (uint8_t)(n << 4); else p[2 + i / 2] = (uint8_t)n; } }
static void build(uint8_t f0, uint8_t b9, uint8_t h0, uint8_t b8) {
    for (int i = 0; i < (int)sizeof stream; i++) stream[i] = 0;
    uint8_t* p = stream;
    p[0] = h0; p[1] = f0; fill(p, 0, 12, 1); p[8] = b8; p[9] = b9; fill(p, 16, 28, 3);
    p = stream + 16; p[0] = 0x00; p[1] = 0x00; fill(p, 0, 28, 4);
    p = stream + 32; p[0] = 0x00; p[1] = 0x01; fill(p, 0, 28, 5);
    for (int b = 3; b < 8; b++) stream[b * 16 + 0] = 0x0C;                 /* silence: shift 12, nibbles 0, flags 00h */
}

static void allOff() {
    w16(0x188, 0); w16(0x18A, 0);
    w16(0x18C, 0xFFFF); w16(0x18E, 0x00FF);
    idle(100000);
}
static void spuOn() {
    cnt = 0xC000;
    w16(0x1AA, cnt);
    w16(0x180, 0); w16(0x182, 0);
    w16(0x184, 0); w16(0x186, 0);
    w16(0x194, 0); w16(0x196, 0); w16(0x198, 0); w16(0x19A, 0); w16(0x190, 0); w16(0x192, 0);
}

#define POLL 96
static void one(uint16_t start, uint16_t pitch, uint8_t f0, uint8_t b9, uint8_t h0 = 0, uint8_t b8 = 0, int pm = 0) {
    build(f0, b9, h0, b8);
    allOff(); spuOn();
    spuDma(0x1000, (uint32_t*)stream, 32, true);
    spuOn();
    w16(0x010, 0); w16(0x012, 0);
    w16(0x014, pitch);
    w16(0x016, start);
    w16(0x018, 0x000F); w16(0x01A, 0x0000);
    w16(0x01E, 0x1000 / 8);                                              /* repeat 1000h */
    if (pm) w16(0x190, 0x0002);                                          /* PMON voice 1, by voice 0 (silent) */
    const uint32_t t0 = edge0();
    if (!t0) { printf("E %03x %04x %02x %02x %02x %02x%s : timeout\n", start, pitch, f0, b9, h0, b8, pm ? " pm" : ""); return; }
    w16(0x188, 0x0002);                                                  /* KON voice 1 */
    int clr = -1, endx = -1; uint16_t ev[POLL];
    for (int n = 0; n < POLL; n++) {
        at(t0, (uint32_t)n);
        const uint16_t e = r16(0x19C); ev[n] = r16(0x01C);
        if (clr < 0 && !(e & 2)) clr = n;
        if (clr >= 0 && endx < 0 && (e & 2)) endx = n;
    }
    spuDma(0x0800, (uint32_t*)ring, 256, false);
    w16(0x18C, 0x0002);
    int s = -1;
    for (int i = 0; i < 512; i++) if (ring[i]) { s = i; break; }
    printf("E %03x %04x %02x %02x %02x %02x%s : %d %d %04x %04x %04x %04x %04x %04x %04x\n", start, pitch, f0, b9, h0, b8, pm ? " pm" : "", clr, endx, ev[4], ev[8], ev[12], ev[16], ev[24], ev[32], ev[48]);
    printf("S %03x %04x %02x %02x %02x %02x%s : %d :", start, pitch, f0, b9, h0, b8, pm ? " pm" : "", s);
    for (int i = 0; i < 64; i++) printf(" %02x", s < 0 ? 0 : (ring[(s + i) & 511] >> 8) & 0xFF);
    printf("\n");
}

int main() {
    printf("\nspu/spu-oddstart\n");
    printf("A key-on from an odd start address. E start pitch F0 B9 H0 B8 : clr endx envx@4 8 12 16 24 32 48; S ... : ring idx : 64 samples >> 8.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00080000u);   /* DPCR: DMA4 on */
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1);                          /* SPU delay: stable sound RAM reads (spu-dma) */
    const uint16_t dtc = r16(0x1AC);
    if (dtc != 0x0004) w16(0x1AC, 0x0004);                    /* SPUSTAT bit 11 needs 1F801DACh bit 2 or 3 */
    w16(0x1A2, 0xFFFE);                                       /* reverb base at the top: no reverb writes near 1000h */
    for (int v = 0; v < 24; v++) { w16((uint32_t)v * 0x10, 0); w16((uint32_t)v * 0x10 + 2, 0); }
    static const uint8_t F[3] = { 0x00, 0x01, 0x03 };
    for (int s = 0; s < 2; s++) for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) one((uint16_t)(0x200 + s), 0x1000, F[a], F[b]);
    one(0x200, 0x1000, 0x45, 0x00); one(0x201, 0x1000, 0x45, 0x00);    /* the case's header flags (end + mute + loop start) */
    for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) one(0x201, 0x0400, F[a], F[b]);   /* the shape: does an odd start's end scale with pitch? */
    one(0x201, 0x0392, 0x45, 0x00); one(0x200, 0x0392, 0x45, 0x00);    /* the case's pitch */
    /* which header byte gives an odd start its shift and filter: block 0's own (H0) or the byte at the odd half (B8) */
    for (int s = 0; s < 2; s++) { one((uint16_t)(0x200 + s), 0x1000, 0x00, 0x00, 0x04, 0x00); one((uint16_t)(0x200 + s), 0x1000, 0x00, 0x00, 0x00, 0x04);
                                  one((uint16_t)(0x200 + s), 0x1000, 0x00, 0x00, 0x10, 0x00); one((uint16_t)(0x200 + s), 0x1000, 0x00, 0x00, 0x00, 0x10); }
    /* round 3 (r3 900013-27: voice 15 from 341h, its block flagged 27h, pitch 208h, PMON on): end + repeat + loop start, a low pitch, PMON */
    one(0x201, 0x0208, 0x27, 0x00); one(0x201, 0x0208, 0x27, 0x00, 0, 0, 1); one(0x200, 0x0208, 0x27, 0x00, 0, 0, 1);
    one(0x201, 0x0208, 0x03, 0x00); one(0x201, 0x1000, 0x27, 0x00); one(0x201, 0x1000, 0x07, 0x00); one(0x201, 0x1000, 0x03, 0x00, 0, 0, 1);
    /* round 4: byte 8 as the first played halfword's header (bytes 10-11 decode with its shift / filter, 12-15 with block 0's). Do the
       dropped bytes 8-9 decode with byte 8's too, or with block 0's? Byte 9 = 70h (nibbles 0 / 7; flags 70h set nothing) gives them data
       that feeds bytes 10-11's filter and the interpolation's history; and filters 2-4 and shift 12 from byte 8. */
    one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x14); one(0x201, 0x1000, 0x00, 0x70, 0x04, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x10, 0x04);
    one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x10); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x14, 0x00);
    one(0x201, 0x1000, 0x00, 0x00, 0x00, 0x20); one(0x201, 0x1000, 0x00, 0x00, 0x00, 0x30); one(0x201, 0x1000, 0x00, 0x00, 0x00, 0x40);
    one(0x201, 0x1000, 0x00, 0x00, 0x00, 0x0C); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x22); one(0x200, 0x1000, 0x00, 0x70, 0x00, 0x14);
    one(0x201, 0x1000, 0x00, 0x70, 0x04, 0x10); one(0x201, 0x1000, 0x00, 0x70, 0x08, 0x20); one(0x201, 0x1000, 0x00, 0x70, 0x0C, 0x14);
    /* round 5: the same split rows each behind a row that ends at an end + mute (the pair a key-on carries is then the same on every
       run; round 4's H0 00h B8 14h row followed a voice that looped block 0 until its key-off, and carried wherever the loop stood).
       Behind 200h F0 01h (block 0 to its end: nibble 3) and behind 200h F0 00h (blocks 0-2: nibbles 4 / 5). */
    one(0x200, 0x1000, 0x01, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x14);
    one(0x200, 0x1000, 0x00, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x14);
    one(0x200, 0x1000, 0x01, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x0C, 0x14);
    one(0x200, 0x1000, 0x01, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x10);
    one(0x200, 0x1000, 0x00, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x10);
    one(0x200, 0x1000, 0x01, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x34);
    one(0x200, 0x1000, 0x00, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x34);
    one(0x200, 0x1000, 0x00, 0x00); one(0x201, 0x1000, 0x00, 0x70, 0x00, 0x24);
    printf("\nspu/spu-oddstart: Done.\n");
    (void)m2; (void)spuDelay;
    for (;;) VSync(0);
}
