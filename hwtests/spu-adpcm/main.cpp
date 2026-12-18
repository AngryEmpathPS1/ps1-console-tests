/*
 * spu/spu-adpcm - SPU-ADPCM DECODED, BLOCK BY BLOCK, FOR EVERY FILTER (2026-12-18, spu-fuzz; main's ask after tools/mutate.js)
 *
 * WHY. tools/mutate.js's first run (4e858e18d): the mutant spu-adpcm-filter4 - filter 4's positive coefficient 122 -> 121 - SURVIVED
 * every gate. Redux's silicon goldens (tools/spugolden.js, not a gate) hold filter-4 blocks, but from another console and scored with
 * their key-on history open. This test decodes known blocks on the console and prints the samples, so a gate (tools/adpcmtest.js)
 * can compare every decoded sample with the console's.
 *
 * WHAT IT DOES. Interrupts off, main volume 0 (nothing heard), the SPU delay 220931E1h (stable sound RAM reads, spu-dma), Timer 2
 * on the system clock. Voice 1 plays at pitch 1000h (one ADPCM sample per output sample) into its capture ring (0800h-0BFFh: after
 * the envelope, before the volume - psx-spx "SPU Memory layout"). ADSR 000Fh / 0000h: attack and sustain both linear +7 at shift
 * 0, so the envelope sits at 7FFFh after a few samples. The stream starts with TWO SILENT filter-0 blocks: the envelope settles,
 * and the decoder's two history samples and the Gaussian's four are 0 when the data starts (so no key-on history, M183's open
 * question, reaches a printed sample). Voice 1 is keyed on just after SPUSTAT bit 11's falling edge (the ring at index 0); the
 * ring is read by DMA4 (twice: the instrument's check) once the stream has ended (its last block: end, no repeat - silence) and
 * before the ring comes round to the data. Printed from the ring's first non-zero sample on (index 16 or later):
 *   PASS 1  filters 0, 1, 2, 3, 4, three blocks each: shift 0 (14 nibbles +7, 14 of -8: the clamp), shift 4 and shift 9 (random
 *           nibbles, a fixed LCG), the history carried from block to block.
 *   PASS 2  header filter values 5, 6, 7 and 12 (bit 7 of the header: filter 4 if the field is three bits, zero taps if four) at shift 4, then filter 1 at shifts 13, 14 and 15.
 *   B p b f s : 28 samples       pass p, block b, filter f, shift s: the decoded samples as the ring holds them (signed)
 *   K p r : start envx dmadiff   rep r: the ring index of the first sample (the key-on's latency), ENVX at sample 40 (7FFF
 *                                expected), halfwords that differ between the two ring reads (0 expected)
 *   R p r : n                    reps 1 and 2: samples that differ from rep 0's (0 expected: decoding draws nothing)
 * THE KEY-ON CLASS beside K (main's ask, 2026-12-18): K is 59 or 60 by the boot's key-on class, RHO's parity (STATUS "spu-adpcm's key-on
 * start 59 / 60 is the boot's key-on class"). First, spu-bootprobe's nine attack rows, copied unchanged (the same voice, edges and ring
 * reads, so RHO is the probe's), then RHO computed here as experiments/spu_bootdraw.js does:
 *   A setting  i:v ...           an attack of period 2 .. 512 (linear, shift 12 .. 20): the ring's first eight changes
 *   H rho mod bad                RHO (the envelope counter's lead on the ring) mod `mod`; `bad` rows that disagree (0 expected)
 * Nothing here writes 1F801DACh another value than 0004h, so the class the A rows read is the one the K rows run in.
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
/* DMA4 between RAM and sound RAM, `words` words in 16-word blocks; an upload settled 100,000 cycles (spu-dma, spu-curvol). */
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
/* SPUSTAT bit 11's falling edge (the capture rings at index 0); 0 on a timeout of ~3 turns of the ring */
static uint32_t edge0() {
    const uint32_t t0 = now();
    while (!(r16(0x1AE) & 0x0800)) { if (now() - t0 > 1536u * SAMPLE) return 0; }
    for (;;) { const uint32_t t = now(); if (!(r16(0x1AE) & 0x0800)) return t; if (t - t0 > 1536u * SAMPLE) return 0; }
}
static void at(uint32_t t0, uint32_t n) { while (now() - t0 < n * SAMPLE) {} }

static uint32_t lcg = 0x2468ACE1u;
static int rnd4() { lcg = lcg * 1103515245u + 12345u; return (int)((lcg >> 16) & 15); }

#define MAXB 24
static uint8_t stream[MAXB * 16] __attribute__((aligned(16)));
static uint16_t ring[512] __attribute__((aligned(16)));
static uint16_t ring2[512] __attribute__((aligned(16)));
static int16_t first[2][MAXB * 28];
static uint8_t hdr[2][MAXB];
static int nblk[2];

/* block b: header (shift | filter << 4), flags, 28 nibbles: kind 0 silent, 1 the clamp (+7 x14, -8 x14), 2 random (the first +7) */
static void block(int b, uint8_t h, uint8_t flags, int kind) {
    uint8_t* p = stream + b * 16;
    p[0] = h; p[1] = flags;
    for (int i = 0; i < 28; i++) {
        int n = kind == 0 ? 0 : kind == 1 ? (i < 14 ? 7 : 8) : (i == 0 ? 7 : rnd4());
        if (i & 1) p[2 + i / 2] |= (uint8_t)(n << 4); else p[2 + i / 2] = (uint8_t)n;
    }
}
static int build(int pass) {
    for (int i = 0; i < MAXB * 16; i++) stream[i] = 0;
    lcg = pass ? 0x13579BDFu : 0x2468ACE1u;
    int b = 0;
    block(b++, 0x0C, 0, 0); block(b++, 0x0C, 0, 0);            /* the silent lead: filter 0, shift 12, nibbles 0 */
    if (pass == 0) {
        for (int f = 0; f <= 4; f++) {
            block(b++, (uint8_t)(0x00 | (f << 4)), 0, 1);
            block(b++, (uint8_t)(0x04 | (f << 4)), 0, 2);
            block(b++, (uint8_t)(0x09 | (f << 4)), (uint8_t)(f == 4 ? 0x01 : 0), 2);
        }
    } else {
        static const uint8_t H[7] = { 0x54, 0x64, 0x74, 0xC4, 0x1D, 0x1E, 0x1F };
        for (int i = 0; i < 7; i++) block(b++, H[i], (uint8_t)(i == 6 ? 0x01 : 0), 2);
    }
    return b;
}

static void allOff() {
    w16(0x188, 0); w16(0x18A, 0);
    w16(0x18C, 0xFFFF); w16(0x18E, 0x00FF);
    idle(100000);
}
static void spuOn() {
    cnt = 0xC000;
    w16(0x1AA, cnt);
    w16(0x180, 0); w16(0x182, 0);                               /* main volume 0: nothing heard */
    w16(0x184, 0); w16(0x186, 0);
    w16(0x194, 0); w16(0x196, 0); w16(0x198, 0); w16(0x19A, 0); w16(0x190, 0); w16(0x192, 0);
}

/* one pass: returns the ring index of the first non-zero sample (-1 none); the samples from there into out */
static int play(int pass, int nb, int16_t* out, uint16_t* envx, int* dmadiff) {
    allOff(); spuOn();
    spuDma(0x1000, (uint32_t*)stream, ((nb * 4 + 15) / 16) * 16, true);
    spuOn();
    w16(0x010, 0); w16(0x012, 0);                               /* voice 1: volume 0 (the ring is before the volume) */
    w16(0x014, 0x1000);
    w16(0x016, 0x1000 / 8);
    w16(0x018, 0x000F); w16(0x01A, 0x0000);
    const uint32_t t0 = edge0();
    if (!t0) { *envx = 0xDEAD; *dmadiff = -1; return -2; }
    w16(0x188, 0x0002);                                         /* KON voice 1 */
    at(t0, 40); *envx = r16(0x01C);
    at(t0, (uint32_t)(nb * 28 + 24));                           /* the stream ended; the ring not yet round to the data */
    spuDma(0x0800, (uint32_t*)ring, 256, false);
    spuDma(0x0800, (uint32_t*)ring2, 256, false);
    w16(0x18C, 0x0002);
    int s = -1, d = 0;
    for (int i = 16; i < 512; i++) if (ring[i]) { s = i; break; }
    const int n = (nb - 2) * 28;
    for (int i = 0; i < n; i++) {
        const int k = s < 0 ? 0 : (s + i) & 511;
        out[i] = s < 0 ? 0 : (int16_t)ring[k];
        if (s >= 0 && ring[k] != ring2[k]) d++;
    }
    *dmadiff = d;
    (void)pass;
    return s;
}

/* ---- the key-on class: spu-bootprobe's attack rows, copied unchanged (its edge, voice1, silence and attackRow) ---- */
#define HALF 256
static uint32_t dcBlock[16] __attribute__((aligned(16)));
static uint16_t cap[HALF * 2] __attribute__((aligned(16)));
static void edgeB(int want) {
    const uint16_t w = want ? 0x0800 : 0;
    const uint32_t t0 = now();
    while ((read16(SPU(0x1AE)) & 0x0800) == w && now() - t0 < 400000u) {}
    while ((read16(SPU(0x1AE)) & 0x0800) != w && now() - t0 < 800000u) {}
}
static void voiceB(uint16_t a1, uint16_t a2) {
    write16(SPU(0x10 + 0x0), 0x3FFF); write16(SPU(0x10 + 0x2), 0x3FFF);
    write16(SPU(0x10 + 0x4), 0x1000);
    write16(SPU(0x10 + 0x6), 0x1000 / 8);
    write16(SPU(0x10 + 0x8), a1); write16(SPU(0x10 + 0xA), a2);
}
static void silenceB() {
    write16(SPU(0x10 + 0xA), 0x0000);
    write16(SPU(0x18C), 0x0002); write16(SPU(0x18E), 0);           /* the fastest release (shift 0) */
    idle(768u * 1100u);                                             /* silence in both halves of the ring */
    write16(SPU(0x18C), 0); write16(SPU(0x18E), 0);
}
static int aN[9], aI[9][8]; static uint16_t aV[9][8];
static void attackRow(int k, uint32_t a) {
    silenceB();
    voiceB((uint16_t)((a << 8) | 0x000F), 0x1FC0);
    edgeB(1);
    write16(SPU(0x188), 0x0002);
    edgeB(0);
    spuDma(0x0A00, (uint32_t*)cap, HALF / 2, false);
    edgeB(1);
    spuDma(0x0800, (uint32_t*)(cap + HALF), HALF / 2, false);
    int n = 0; uint16_t last = 0;
    for (int i = 0; i < HALF * 2 && n < 8; i++) if (cap[i] != last) { aI[k][n] = i; aV[k][n] = cap[i]; last = cap[i]; n++; }
    aN[k] = n;
}

int main() {
    printf("\nspu/spu-adpcm\n");
    printf("SPU-ADPCM decoded into voice 1's capture ring. B pass block filter shift : 28 samples; K pass rep : start envx dmadiff;\n");
    printf("R pass rep : samples unlike rep 0's. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00080000u);   /* DPCR: DMA4 on */
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1);
    const uint16_t dtc = r16(0x1AC);                            /* the transfer control the boot left (0004h keeps the class) */
    if (dtc != 0x0004) w16(0x1AC, 0x0004);                      /* SPUSTAT bit 11 needs 1F801DACh bit 2 or 3 */

    /* the class first, as spu-bootprobe measures it: its setup, its DC block at 1000h, its nine attack rows */
    w16(0x180, 0); w16(0x182, 0); w16(0x184, 0); w16(0x186, 0); w16(0x198, 0); w16(0x19A, 0);
    w16(0x1A2, 0xFFFE);
    for (int v = 0; v < 24; v++) { w16((uint32_t)v * 0x10, 0); w16((uint32_t)v * 0x10 + 2, 0); }
    cnt = 0xC000; w16(0x1AA, cnt);
    uint8_t* db = (uint8_t*)dcBlock;
    for (int i = 0; i < 64; i++) db[i] = 0;
    db[1] = 0x07;
    for (int i = 2; i < 16; i++) db[i] = 0x44;
    spuDma(0x1000, dcBlock, 16, true);
    for (int k = 0; k < 9; k++) attackRow(k, (uint32_t)(12 + k) << 2);   /* linear attack, step 0, shift 12 .. 20 */
    /* RHO as experiments/spu_bootdraw.js reads it: a row of period P = 2 << k steps first at ring index i where (N - ring) mod P = (P/2 - i) mod P */
    int rho = -1, mod = 1, bad = 0;
    for (int k = 0; k < 9; k++) {
        if (!aN[k]) continue;
        const int P = 2 << k, d = (((P >> 1) - aI[k][0]) % P + P) % P;
        if (rho >= 0 && d % mod != rho % mod) { bad++; continue; }
        rho = d; mod = P;
    }
    silenceB();

    static int16_t rep[MAXB * 28];
    static int kstart[2][3], kdiff[2][3], rdiff[2][3];
    static uint16_t kenv[2][3];
    for (int pass = 0; pass < 2; pass++) {
        nblk[pass] = build(pass);
        for (int b = 0; b < nblk[pass]; b++) hdr[pass][b] = stream[b * 16];
        for (int r = 0; r < 3; r++) {
            kstart[pass][r] = play(pass, nblk[pass], r ? rep : first[pass], &kenv[pass][r], &kdiff[pass][r]);
            rdiff[pass][r] = 0;
            if (r) for (int i = 0; i < (nblk[pass] - 2) * 28; i++) if (rep[i] != first[pass][i]) rdiff[pass][r]++;
        }
    }
    allOff();
    write32(0x1F801014, spuDelay);
    write16(T2_MODE, m2);
    ExitCriticalSection();

    printf("D %04x\n", dtc);
    for (int k = 0; k < 9; k++) {
        printf("A %x", (unsigned)((12 + k) << 2));
        for (int n = 0; n < aN[k]; n++) printf(" %d:%x", aI[k][n], aV[k][n]);
        printf("\n");
    }
    printf("H %d %d %d\n", rho, mod, bad);
    for (int pass = 0; pass < 2; pass++) {
        for (int r = 0; r < 3; r++) printf("K %d %d : %d %04x %d\n", pass + 1, r, kstart[pass][r], kenv[pass][r], kdiff[pass][r]);
        for (int r = 1; r < 3; r++) printf("R %d %d : %d\n", pass + 1, r, rdiff[pass][r]);
        for (int b = 2; b < nblk[pass]; b++) {
            const uint8_t h = hdr[pass][b];
            printf("B %d %d %d %d :", pass + 1, b - 2, h >> 4, h & 15);
            for (int i = 0; i < 28; i++) printf(" %d", first[pass][(b - 2) * 28 + i]);
            printf("\n");
        }
    }
    printf("\nspu/spu-adpcm: Done.\n");
    for (;;) VSync(0);
}
