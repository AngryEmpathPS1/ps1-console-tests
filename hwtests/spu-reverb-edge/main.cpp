/*
 * spu/spu-reverb-edge - the reverb's arithmetic at its -8000h volumes, read back out of sound RAM (2026-12-19, spu-fuzz).
 *
 * WHY. Two special cases in this core's reverb are the emulators' choice and no console measured them
 * (src/psx.js rvNeg, rvIiasmEven):
 *   - the all-pass stages multiply by -vAPF1 and -vAPF2. At vAPF = 8000h (-32768) the negate overflows: this core
 *     (mednafen, DuckStation) saturates it to +7FFFh; a plain 16-bit negate gives 8000h again (-32768) and the
 *     stage's sign flips.
 *   - the IIR multiplies its history by (8000h - vIIR). At vIIR = 8000h that is 10000h, which does not fit in 16 bits:
 *     this core takes it as -65536 times the history, the history -8000h giving 0.
 * hwtests/spu-reverb matches the SCPH-9001 halfword for halfword (M374), but its preset, psx-spx's Studio Small, has
 * neither (vAPF 5280h / 4EC0h, vIIR 70F0h). Tools' mutation run, 2026-12-18 (commit 75801ff6c, experiments/mutants/
 * spu-rvneg-edge): a core whose negate gives 8000h passes every gate. This test is the missing one.
 *
 * WHAT IT DOES. spu-reverb's run, unchanged (its sync, zeroing, the voice, 1,000.5 reverb steps, the area read back by
 * DMA with sound RAM reads stable), on four presets, each Studio Small with one change:
 *   CONTROL  none - the IMPULSE checksum should be spu-reverb's own (b0a72ea3 on this core at v0.377.504).
 *   APF      vAPF1 = vAPF2 = 8000h. IMPULSE, then DC 4000h for 1 s (distinct values).
 *   APF1     vAPF1 = 8000h only. IMPULSE.
 *   IIR      vIIR = 8000h. IMPULSE, then DC 4000h for 1 s.
 * Each IMPULSE prints its non-zero count and checksum, and its non-zero rows of 16 halfwords from 7E0C0h.
 *
 * READ IT LIKE THIS. CONTROL equal to spu-reverb's console runs says the run itself is sound. Then APF / APF1 equal to
 * this core's say the saturated negate; a console that reads them differently gives the rule by its first differing
 * row. The DC sections cannot shift by a step, so they are the check when an IMPULSE reads a step apart (the 7501
 * does on spu-reverb). No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) {}
}
/* DMA4 between RAM and sound RAM, `words` words in 16-word blocks (spu-reverb's, with its busy-flag wait). */
static void spuDma(uint32_t spuAddr, uint32_t* ram, int words, bool toSpu) {
    spuMode(0);
    write16(SPU(0x1A6), (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)(words / 16) << 16) | 16);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 4000000 && (read32(0x1F8010C8) & 0x01000000); i++) {}
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x0400); i++) {}
    if (toSpu) idle(100000);
    spuMode(0);
}

static const uint16_t STUDIO_SMALL[32] = {
    0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00,
    0x5280, 0x4EC0, 0x03E4, 0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266,
    0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135, 0x01D2, 0x00B7,
    0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000,
};
static uint16_t preset[32];
#define WA_SIZE 0x1F40u
#define WA_BASE (0x80000u - WA_SIZE)                            /* 7E0C0h */
#define WA_WORDS (WA_SIZE / 4)                                  /* 2,000 */

uint32_t area[WA_WORDS] __attribute__((aligned(16)));
uint32_t blocks[16] __attribute__((aligned(16)));               /* 4 ADPCM blocks of 16 bytes */

static void run(uint32_t cycles) {
    write16(SPU(0x188), 0); write16(SPU(0x18A), 0);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);   /* KOFF every voice */
    idle(200000);
    cnt = 0xC000; write16(SPU(0x1AA), cnt);                     /* SPU on, unmuted, reverb master off */
    write16(SPU(0x1AC), 0x0004);
    for (int i = 0; i < (int)WA_WORDS; i++) area[i] = 0;
    spuDma(WA_BASE, area, WA_WORDS, true);                      /* the work area zeroed */
    spuDma(0x1000, blocks, 16, true);                           /* the sample */
    for (int i = 0; i < 32; i++) write16(SPU(0x1C0 + 2 * i), preset[i]);
    write16(SPU(0x180), 0x3FFF); write16(SPU(0x182), 0x3FFF);   /* main volume */
    write16(SPU(0x184), 0x4000); write16(SPU(0x186), 0x4000);   /* reverb output volume */
    write16(SPU(0x194), 0); write16(SPU(0x196), 0);             /* no FM */
    write16(SPU(0x198), 0x0001); write16(SPU(0x19A), 0);        /* EON: voice 0 into the reverb */
    write16(SPU(0x000), 0x3FFF); write16(SPU(0x002), 0x3FFF);   /* voice 0: volume */
    write16(SPU(0x004), 0x1000);                                /* 44.1 kHz */
    write16(SPU(0x006), 0x1000 / 8);                            /* start */
    write16(SPU(0x008), 0x000F);                                /* linear attack at the fastest rate, sustain level max */
    write16(SPU(0x00A), 0x0000);
    cnt |= 0x0080; write16(SPU(0x1AA), cnt);                    /* reverb master enable */
    const uint16_t b0 = read16(SPU(0x1AE)) & 0x0800;            /* the sync: SPUSTAT bit 11 changes at a sample boundary */
    while ((read16(SPU(0x1AE)) & 0x0800) == b0) now();
    const uint32_t t0 = now();
    write16(SPU(0x1A2), (uint16_t)(WA_BASE / 8));               /* mBASE, and the buffer address */
    write16(SPU(0x188), 0x0001);                                /* KON voice 0 */
    while (now() - t0 < cycles) {}
    cnt &= (uint16_t)~0x0080; write16(SPU(0x1AA), cnt);          /* no more reverb writes */
    idle(20000);
    spuDma(WA_BASE, area, WA_WORDS, false);
    write16(SPU(0x18C), 0x0001);                                /* KOFF */
}

static void setImpulse() {
    uint8_t* b = (uint8_t*)blocks;
    for (int i = 0; i < 64; i++) b[i] = 0;
    b[18] = 0x07;                                               /* block 1, sample 0 = 7000h */
    b[33] = 0x07;                                               /* block 2: silence looping on itself */
}
static void setDc() {
    uint8_t* b = (uint8_t*)blocks;
    for (int i = 0; i < 64; i++) b[i] = 0;
    b[1] = 0x07;
    for (int i = 2; i < 16; i++) b[i] = 0x44;                   /* one block of 4000h looping on itself */
}
static void impulse(const char* name) {
    setImpulse();
    run(1000u * 1536u + 768u);
    uint32_t sum = 0; int nz = 0;
    const uint16_t* h = (const uint16_t*)area;
    for (int i = 0; i < (int)(WA_SIZE / 2); i++) { sum = sum * 31u + h[i]; if (h[i]) nz++; }
    printf("\n%s IMPULSE, 1,000.5 steps: %d non-zero halfwords, checksum %08x. Non-zero rows of 16 from 7E0C0h:\n", name, nz, sum);
    for (int r = 0; r < (int)(WA_SIZE / 32); r++) {
        bool any = false;
        for (int k = 0; k < 16; k++) if (h[r * 16 + k]) any = true;
        if (!any) continue;
        printf("  %05x:", (unsigned)(WA_BASE + r * 32));
        for (int k = 0; k < 16; k++) printf(" %04x", h[r * 16 + k]);
        printf("\n");
    }
}
static void dc(const char* name) {
    setDc();
    run(33868800u);
    const uint16_t* h = (const uint16_t*)area;
    static uint16_t val[64]; static int count[64]; int nv = 0, other = 0;
    for (int i = 0; i < (int)(WA_SIZE / 2); i++) {
        int k = 0;
        while (k < nv && val[k] != h[i]) k++;
        if (k == nv) { if (nv < 64) { val[nv] = h[i]; count[nv++] = 1; } else other++; }
        else count[k]++;
    }
    printf("\n%s DC 4000h, 1 s: %d distinct values (and %d halfwords beyond the first 64), value x count:\n", name, nv, other);
    for (int k = 0; k < nv; k++) { printf("  %04x x%-4d", val[k], count[k]); if (k % 6 == 5) printf("\n"); }
    printf("\n");
}

int main() {
    printf("\nspu/spu-reverb-edge\n");
    printf("Studio Small with vAPF1/vAPF2 or vIIR at 8000h: the work area after an impulse and a DC input. No assertions.\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);                  /* DMA4 on */
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1);                            /* stable sound RAM reads (spu-reverb) */

    for (int i = 0; i < 32; i++) preset[i] = STUDIO_SMALL[i];
    impulse("CONTROL");
    preset[8] = 0x8000; preset[9] = 0x8000;
    impulse("APF"); dc("APF");
    preset[9] = STUDIO_SMALL[9];
    impulse("APF1");
    for (int i = 0; i < 32; i++) preset[i] = STUDIO_SMALL[i];
    preset[2] = 0x8000;
    impulse("IIR"); dc("IIR");

    write16(T2_MODE, m2);
    write32(0x1F801014, spuDelay);
    ExitCriticalSection();
    printf("\nspu/spu-reverb-edge: Done.\n");
    for (;;) VSync(0);
}
