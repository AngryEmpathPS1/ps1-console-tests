/*
 * spu/spu-noise1 - THE NOISE GENERATOR'S FEEDBACK TAPS, READ OFF VOICE 1'S CAPTURE RING (queue session, 2026-12-21; main's order after mutation
 * batch 5: the thin kill spu-noise-lfsr-tap - the LFSR's bit 12 tap moved to bit 13 - was seen by the `state` gate alone; no test prints a noise sample).
 *
 * THE METHOD. The noise unit is a 16-bit shift register; with SPUCNT's noise clock at its fastest (bits 8-13 = 3Ch: shift 15, step 0) it steps once a
 * sample, and a voice with its NON bit set outputs the register as its sample. Voice 1's output after the ADSR is captured into sound RAM 0800h-0BFFh, a
 * ring of 512 consecutive samples. At envelope 7FFFh the captured halfword is (n * 7FFFh) >> 15: n for a negative register, n - 1 for a positive one, so n
 * is recovered (a 0 sample is skipped). For each consecutive pair (a, b) the program counts how often b is a's register stepped once:
 *    shift  b's top 15 bits are a's low 15 (any tap set: the control)
 *    model  and the new low bit is  bit15 ^ bit12 ^ bit11 ^ bit10 ^ 1   (mednafen's / this core's taps)
 *    alt13  the same with bit 13 for bit 12 (the mutant)       noinv  the model's parity without the ^ 1
 * Nothing is heard: main volume 0, reverb off, CD off, every other voice keyed off. The voice loops a one-block sample at 1000h (flags 03h).
 *   "NOISE env=<7fff?> pairs=<n> shift=<n> model=<n> alt13=<n> noinv=<n>"   counts over the ring's 511 pairs (one or two break where the write pointer is)
 *   "NOISEREL shift=<YES|NO> model=<YES|NO> alt13=<YES|NO> noinv=<YES|NO>"   YES = at least 95% of the pairs: the row a gate keeps
 * No assertions. Every wait is bounded. THE RULE: run here first: `node tools/hwrunner.js spu-noise1 --emu --lock`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR     0x1F8010F0u
#define SPU(o) (0x1F801C00u + (o))
#define SAMPLE 768u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }   /* units of 8 cycles */
static void idle(uint32_t u) { const uint32_t t0 = now(); while (now() - t0 < u) {} }
static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}
static int dmaStuck = 0;
static void dma(uint32_t spuAddr, uint32_t* ram, int blocks, bool toSpu) {
    spuMode(0);
    write16(SPU(0x1A6), (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)blocks << 16) | 16u);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 2000000 && (read32(0x1F8010C8) & 0x01000000); i++) { now(); }
    if (read32(0x1F8010C8) & 0x01000000) { write32(0x1F8010C8, 0); dmaStuck++; }
    if (toSpu) idle(100 * SAMPLE);
    spuMode(0);
}
static uint32_t blk[16] __attribute__((aligned(16)));
static uint32_t got[1024] __attribute__((aligned(16)));

static inline uint32_t bit(uint32_t n, int b) { return (n >> b) & 1u; }

int main() {
    printf("\nspu/spu-noise1\n");
    printf("Noise generator taps from voice 1's capture ring: shift / model (15,12,11,10 ^1) / alt13 / noinv pair counts\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0x0200); lastT = read16(T2_COUNT); clk = 0;
    const uint32_t dpcr = read32(DPCR), spuDelay = read32(0x1F801014);
    const uint16_t cnt0 = read16(SPU(0x1AA)), mv0 = read16(SPU(0x180)), mv1 = read16(SPU(0x182));
    write32(DPCR, dpcr | 0x00080000u);
    write32(0x1F801014, 0x220931E1);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);        /* every voice keyed off */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);                   /* main volume 0 */
    cnt = 0xC000 | (0x3Cu << 8);                                      /* on, unmuted, noise clock shift 15 step 0; CD, reverb, external off */
    write16(SPU(0x1AA), cnt);
    idle(200 * SAMPLE);
    for (int i = 0; i < 16; i++) blk[i] = 0;
    blk[0] = 0x00000300u;                                             /* shift / filter 00h, flags 03h (end + repeat): loops in place */
    dma(0x1000, blk, 1, true);
    write16(SPU(0x1C0 + 0x00 + 0), 0);                                /* (no reverb write: bit 7 of SPUCNT is clear) */
    const uint32_t v = 0x1C10;                                        /* voice 1 */
    write16(v + 0x00, 0); write16(v + 0x02, 0);                       /* volumes 0 */
    write16(v + 0x04, 0x1000);                                        /* 44.1 kHz */
    write16(v + 0x06, 0x1000 / 8);                                    /* start 1000h */
    write16(v + 0x08, 0x000F);                                        /* attack linear shift 0 step 0, decay 0, sustain level F */
    write16(v + 0x0A, 0x0000);
    write16(0x1F801D94, 0x0002); write16(0x1F801D96, 0);              /* NON: voice 1 */
    write16(0x1F801D88, 0x0002); write16(0x1F801D8A, 0);              /* KON: voice 1 */
    idle(6000 * SAMPLE);                                              /* the envelope's attack is 4,682 samples */
    const uint32_t env = read16(v + 0x0C);
    dma(0x0000, got, 64, false);
    const int16_t* g = (const int16_t*)got;
    int pairs = 0, sh = 0, mo = 0, a13 = 0, ni = 0;
    for (int i = 0; i < 511; i++) {
        const int16_t a = g[1024 + i], b = g[1024 + i + 1];
        if (a == 0 || b == 0) continue;
        const uint32_t na = (uint16_t)(a >= 0 ? a + 1 : a), nb = (uint16_t)(b >= 0 ? b + 1 : b);
        pairs++;
        if ((nb >> 1) == (na & 0x7FFFu)) {
            sh++;
            const uint32_t p = bit(na, 15) ^ bit(na, 12) ^ bit(na, 11) ^ bit(na, 10);
            const uint32_t q = bit(na, 15) ^ bit(na, 13) ^ bit(na, 11) ^ bit(na, 10);
            if ((nb & 1u) == (p ^ 1u)) mo++;
            if ((nb & 1u) == (q ^ 1u)) a13++;
            if ((nb & 1u) == p) ni++;
        }
    }
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    write16(0x1F801D94, 0); write16(0x1F801D96, 0);
    write16(SPU(0x180), mv0); write16(SPU(0x182), mv1); write16(SPU(0x1AA), cnt0);   /* put back as found */
    write32(0x1F801014, spuDelay); write32(DPCR, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    const int thr = pairs * 95 / 100;
    printf("NOISE env=%04x pairs=%d shift=%d model=%d alt13=%d noinv=%d dmaStuck=%d\n", (unsigned)env, pairs, sh, mo, a13, ni, dmaStuck);
    printf("NOISEREL shift=%s model=%s alt13=%s noinv=%s\n", sh >= thr ? "YES" : "NO", mo >= thr ? "YES" : "NO", a13 >= thr ? "YES" : "NO", ni >= thr ? "YES" : "NO");
    printf("\nspu/spu-noise1: Done.\n");
    for (;;) VSync(0);
    return 0;
}
