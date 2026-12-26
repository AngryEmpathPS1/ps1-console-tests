/*
 * timer/t1-chip - which chip decides how Timer 1 takes its sync while it counts hblanks, the CPU's timer block or the GPU? (2026-12-25, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The SCPH-1000 and 1001 differ from every newer console twice: a MODE write from hblanks to hblanks leaves the sync setting as it was (experiments/findings2/time.md, 59), and mode 1 touches 262
 * before it goes to 0, a cycle behind the tick (fresh-time-b, 59 b). Both have the old CPU (PRID 0 / 1) and the old GPU. The second SCPH-1001 has PRID 1 and the NEW GPU: it tells the two apart.
 *
 * WHAT. Timer 2 on the system clock is the clock. (K) each sync mode written over 0100h just behind a v-blank: the count when the next v-blank comes, and 24 lines on. (P) the same over 0101h (pause in v-blank), itself written from the system clock. (S) the same over 0000h.
 * (M) mode 1 written over 0000h, then over 0100h: every change of the count for 90 frames: how often each highest count came, and the mean time from one count to the next around the reset.
 * (B) the way back: 0001h to 0007h written over 0500h just behind a v-blank: the count 1,000 and 50,000 cycles later, and the count when the next v-blank comes.
 * EVERY WAIT HAS A LIMIT (that console has no cart): a loop that waits counts its own passes as well, so it ends even if no timer runs.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js t1-chip --quiet=24000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define GP1 0x1F801814u
#define GPUREAD 0x1F801810u

static uint32_t clk; static uint16_t lastT; static int lost;
static uint32_t now() { const uint16_t t = read16(T2C); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
/* waits, each with a limit of passes: a pass is 10 cycles or more */
static bool vblank() { write32(I_STAT, ~1u); for (int i = 0; i < 200000; i++) { now(); if (read32(I_STAT) & 1) { write32(I_STAT, ~1u); return true; } } lost++; return false; }
static void until(uint32_t t0, uint32_t c) { for (int i = 0; i < 40000; i++) if (now() - t0 >= c) return; lost++; }
static uint32_t prid() { uint32_t v; __asm__ volatile("mfc0 %0, $15; nop; nop" : "=r"(v)); return v; }

static void rows(char tag, uint16_t from, uint16_t clock) {
    for (int m = -1; m < 4; m++) {
        const uint16_t to = (uint16_t)(clock | (m < 0 ? 0 : (m << 1) | 1));
        write16(T1M, 0); write16(T1M, from); vblank(); const uint32_t w = now(); until(w, 60);   /* from the system clock: `from` is taken as written on every console */
        write16(T1M, to); const uint32_t t0 = now(); uint16_t a = 0, b = 0;
        if (tag == 'B') { until(t0, 1000); a = read16(T1C); until(t0, 50000); b = read16(T1C); }
        uint16_t c = 0; write32(I_STAT, ~1u); bool ok = false; for (int i = 0; i < 200000; i++) { c = read16(T1C); now(); if (read32(I_STAT) & 1) { ok = true; break; } }
        const uint32_t t1 = now(); until(t1, 24u * 2152u); const uint16_t d = read16(T1C); const uint16_t md = read16(T1M);
        if (tag == 'B') printf("  B %04X over %04X: %5u after 1,000 cycles, %5u after 50,000; at the next v-blank %5u, 24 lines on %5u  MODE %04X%s\n", to, from, a, b, c, d, md & 0x7FF, ok ? "" : " NO VBLANK");
        else printf("  %c %04X over %04X: at the next v-blank %5u, 24 lines on %5u  MODE %04X%s\n", tag, to, from, c, d, md & 0x7FF, ok ? "" : " NO VBLANK");
    }
}

#define FRAMES 90
static void mode1(uint16_t from) {
    static uint32_t sum[12], cnt[12], tops[8]; for (int i = 0; i < 12; i++) sum[i] = cnt[i] = 0; for (int i = 0; i < 8; i++) tops[i] = 0;
    write16(T1M, 0); write16(T1M, from); vblank(); const uint32_t w = now(); until(w, 60); write16(T1M, 0x0103);
    int resets = 0, other = 0; uint16_t last = read16(T1C), tl = read16(T2C), top = 0;
    for (uint32_t pass = 0; pass < 6000000u && resets < FRAMES; pass++) {
        const uint16_t c = read16(T1C); if (c == last) { if (top > 1000) break; continue; }
        const uint16_t t = read16(T2C); const uint32_t d = (uint16_t)(t - tl); int k = -1;
        if (c == last + 1 && last >= 258 && last <= 263) k = last - 258; else if (c == 0 && last >= 260 && last <= 263) k = 6 + last - 260; else if (last == 0 && c == 1) k = 10; else if (last == 1 && c == 2) k = 11; else if (c != last + 1) other++;
        if (resets > 1 && k >= 0) { sum[k] += d; cnt[k]++; }
        if (c < last) { if (resets > 1) tops[top >= 259 && top <= 265 ? top - 259 : 7]++; resets++; top = 0; } if (c > top) top = c;
        last = c; tl = t;
    }
    printf("  M 0103 over %04X: %d resets", from, resets); if (resets < 2) { printf(", the count ran to %u\n", top); return; }
    printf(", highest count"); for (int i = 0; i < 8; i++) if (tops[i]) { if (i < 7) printf(" %d x%u", 259 + i, (unsigned)tops[i]); else printf(" other x%u", (unsigned)tops[i]); }
    printf("; steps of another kind %d\n    mean cycles", other);
    static const char* const n[12] = { "258>259", "259>260", "260>261", "261>262", "262>263", "263>264", "260>0", "261>0", "262>0", "263>0", "0>1", "1>2" };
    for (int i = 0; i < 12; i++) if (cnt[i]) printf("  %s %u (x%u)", n[i], (unsigned)((sum[i] + cnt[i] / 2) / cnt[i]), (unsigned)cnt[i]); printf("\n");
}

int main() {
    printf("\ntimer/t1-chip\nTimer 1 on hblanks: which chip takes its sync. No assertions - compare against your emulator.\n");
    write32(GP1, 0x10000007u); const uint32_t type = read32(GPUREAD); printf("  PRID %08x  GP1(10h:07h) %08x  GPUSTAT %08x\n", (unsigned)prid(), (unsigned)type, (unsigned)read32(GP1));
    EnterCriticalSection();
    const uint16_t m1 = read16(T1M), m2 = read16(T2M); write16(T2M, 0); lastT = read16(T2C); clk = 0;
    rows('K', 0x0100, 0x0100); rows('P', 0x0101, 0x0100); rows('S', 0x0000, 0x0100); mode1(0x0000); mode1(0x0100); rows('B', 0x0500, 0x0000);
    write16(T1M, m1); write16(T2M, m2);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t1-chip: Done.\n");
    for (;;) VSync(0);
}
