/*
 * spu/spu-envslow - the sustain's slowest rates, every step setting, below and above 6000h (spu-fuzz, 2026-12-25)
 *
 * WHY. hwtests/fuzz-spu-ring id 413: a sustain that rises exponentially at rate 79h from 7F7Fh climbs 6 every 32 samples on the SCPH-7001 and 9001; every reference holds it still.
 * hwtests/spu-envring ran the sustain with step bits 0 and even shifts only, and there the slow rates do hold still.
 *
 * WHAT IT DOES. As spu-envring: interrupts off, no disc, sound out muted, voice 1 loops a block of 7000h, its capture ring read back as the envelope's waveform (512 samples, value =
 * envelope x 7000h / 8000h). For each of four modes (0 linear rise, 1 linear fall, 2 exponential rise, 3 exponential fall), each sustain rate 58h to 7Fh and two sustain levels
 * (F: entered at 7F7Fh, decay shift 7; 5: entered below 3000h, decay shift 0): one key-on. Then the exponential rise at 74h to 7Fh again with a release of 34h in ADSR2's low six bits for 1Fh.
 *
 * READ IT LIKE THIS. A line: E, mode, rate, level, release bits; then the value 40 samples in; every later change as index:value, eight at most; then = and the ring's last value.
 * There are no assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js spu-envslow --frames=9000 --quiet=3000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define HALF 256

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) {}
}
static void spuDma(uint32_t spuAddr, uint32_t* ram, int words, bool toSpu) {
    spuMode(0);
    write16(SPU(0x1A6), (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)(words / 16) << 16) | 16);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 4000000 && (read32(0x1F8010C8) & 0x01000000); i++) {}
    if (toSpu) idle(4000);
    spuMode(0);
}
static void edge(int want) {
    const uint16_t w = want ? 0x0800 : 0;
    const uint32_t t0 = now();
    while ((read16(SPU(0x1AE)) & 0x0800) == w && now() - t0 < 400000u) {}
    while ((read16(SPU(0x1AE)) & 0x0800) != w && now() - t0 < 800000u) {}
}
static uint32_t dcBlock[16] __attribute__((aligned(16)));
static uint16_t cap[HALF * 2] __attribute__((aligned(16)));

static void run(char tag, uint32_t setting, uint16_t a1, uint16_t a2, int offAt) {
    write16(SPU(0x18C), 0x0002); write16(SPU(0x18E), 0);
    write16(SPU(0x10 + 0xA), 0x001F);
    idle(768u * 1100u);                                          /* silence in both halves */
    write16(SPU(0x10 + 0x4), 0x1000);
    write16(SPU(0x10 + 0x6), 0x1000 / 8);
    write16(SPU(0x10 + 0x8), a1);
    write16(SPU(0x10 + 0xA), a2);
    write16(SPU(0x18C), 0); write16(SPU(0x18E), 0);
    edge(1);
    write16(SPU(0x188), 0x0002);
    if (offAt >= 0) { idle((uint32_t)offAt * 768u); write16(SPU(0x18C), 0x0002); }
    edge(0);
    spuDma(0x0A00, (uint32_t*)cap, HALF / 2, false);
    edge(1);
    spuDma(0x0800, (uint32_t*)(cap + HALF), HALF / 2, false);
    printf("%c %x %x %x %x %x", tag, setting >> 12, (setting >> 4) & 0x7F, setting & 15, a2 & 0x3F, cap[40]);
    int n = 0;
    uint16_t last = cap[40];
    for (int i = 41; i < HALF * 2 && n < 8; i++) if (cap[i] != last) { printf(" %d:%x", i, cap[i]); last = cap[i]; n++; }
    printf(" = %x\n", cap[HALF * 2 - 1]);
}

int main() {
    printf("\nspu/spu-envslow\n");
    printf("Voice 1 playing 7000h, its capture ring: mode, rate, level, release; the value at 40, its changes, = the last. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    for (int v = 0; v < 24; v++) { write16(SPU((uint32_t)v * 0x10), 0); write16(SPU((uint32_t)v * 0x10 + 2), 0); }
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    write16(SPU(0x1AC), 0x0004);
    uint8_t* b = (uint8_t*)dcBlock;
    for (int i = 0; i < 64; i++) b[i] = 0;
    b[1] = 0x07;
    for (int i = 2; i < 16; i++) b[i] = 0x77;
    spuDma(0x1000, dcBlock, 16, true);
    for (uint32_t m = 0; m < 4; m++) for (uint32_t r = 0x58; r < 0x80; r++) for (uint32_t l = 5; l <= 15; l += 10)
        run('E', (m << 12) | (r << 4) | l, (uint16_t)(l == 15 ? 0x007F : 0x0005), (uint16_t)((((m >> 1) & 1) << 15) | ((m & 1) << 14) | (r << 6) | 0x1F), -1);
    for (uint32_t r = 0x74; r < 0x80; r++) run('E', (2u << 12) | (r << 4) | 15, 0x007F, (uint16_t)(0x8000 | (r << 6) | 0x34), -1);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    write32(0x1F801014, spuDelay);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-envslow: Done.\n");
    for (;;) VSync(0);
}
