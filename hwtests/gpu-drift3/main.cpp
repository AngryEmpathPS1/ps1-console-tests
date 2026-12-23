/*
 * gpu/gpu-drift3 - hwtests/gpu-drift's first three lines: 216 frames, one semi 256x32 probe a frame (queue session, 2026-12-22). WHY: v0.377.423 (land_fillwidth) made every probe of
 * gpu-drift ~45 cycles dearer than on six consoles and no gate runs it; the whole test takes 447 s here, and the fault is in its first line. The rows gate (tools/rowsgate.js) runs this.
 * Read it as gpu-drift: c (under 6,600 cycles) or D a frame, 72 a line, the fastest and slowest of each after it. No assertions.
 * THE RULE: `node tools/hwrunner.js gpu-drift3 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 40000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

static char line[73];
static uint16_t cost[3600];
/* one line: frames f0..f0+71 as c / D, then the cheap and dear ranges */
static void show(int f0) {
    uint32_t clo = 0xFFFFFFFFu, chi = 0, dlo = 0xFFFFFFFFu, dhi = 0;
    for (int i = 0; i < 72; i++) {
        const uint32_t t = cost[f0 + i];
        const bool cheap = t < 6600u;
        if (cheap) { clo = t < clo ? t : clo; chi = t > chi ? t : chi; } else { dlo = t < dlo ? t : dlo; dhi = t > dhi ? t : dhi; }
        line[i] = cheap ? 'c' : 'D';
    }
    line[72] = 0;
    printf("  %s", line);
    if (chi) printf("  c %u..%u", (unsigned)clo, (unsigned)chi);
    if (dhi) printf("  D %u..%u", (unsigned)dlo, (unsigned)dhi);
    printf("\n");
}
int main() {
    printf("\ngpu/gpu-drift3\n");
    printf("216 frames: a VBlank wait, 200,000 idle cycles, a semi 256x32 probe - c (under 6,600 cycles) or D, 72 a line.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u);
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    for (int f = 0; f < 216; f++) {
        waitReady();
        write32(I_STAT, ~1u);
        { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
        { const uint32_t t0 = now(); while (now() - t0 < 200000u) {} }
        const uint32_t t0 = now();
        write32(GP0, 0x62204080u); write32(GP0, xy(0, 16)); write32(GP0, xy(256, 32));
        uint32_t t;
        for (;;) { t = now() - t0; if ((read32(GP1) & 0x14000000u) == 0x14000000u) break; if (t > 40000000u) break; }
        cost[f] = (uint16_t)(t > 65535u ? 65535u : t);
        if (f % 72 == 71) { ExitCriticalSection(); show(f - 71); EnterCriticalSection(); }   /* a line a 72 frames: the runner ends a quiet test */
    }
    waitReady();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-drift3: Done.\n");
    for (;;) VSync(0);
}
