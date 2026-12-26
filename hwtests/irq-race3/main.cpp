/*
 * cpu/irq-race3 - the same questions for the overflow, for the slower clocks and for the VBlank (2026-12-25, zero-reach; behind irq-race, irq-race2 and tmr-irq)
 *
 * WHY. Those three pinned the TARGET on the SYSTEM CLOCK: MODE bit 11, then bit 10 low for 2 cycles, I_STAT where bit 10 rises again, the CPU's line 3 later. src raises everything on the slower clocks
 * when the count LEAVES the target (T + 1), a whole tick later than when it arrives, unless the timer resets there; no log says which. And the 3 cycles to the CPU are measured for timers and for stores only.
 *
 * WHAT IT DOES. Timer 2 on the system clock as in irq-race2 (one event a cell, d = 0..63 no-ops, cached):
 *   FLAG / STAT  one read of MODE (a digit: bit 10 + 2 x bit 11 + 4 x bit 12) or of I_STAT (bit 6) at the end of the slide: the target reached from COUNT = 1000h - 40, the wrap from COUNT = FFFFh - 40, both
 *   REMODE       running with MODE = 50h and target 45, the store writes MODE again (50h; 0; D0h), I_STAT read ~10 cycles on: does it cancel an interrupt on its way?
 *   RECOUNT      the same in toggle mode with COUNT = 8000h (irq-race2's COUNT row was pulse mode)
 *   LEAD         every clock: a loop reads I_STAT, MODE and COUNT until the interrupt or the reached bit shows, 128 events from three ticks before: how often the bit was seen first, the interrupt first,
 *                both, and the counts read behind them ("count x n")
 *   STORM        interrupts on, a store that acknowledges every ~20 cycles, one interrupt a turn: entries with the bit set and with it gone, for Timer 2 (256) and for the VBlank (128)
 * No assertions. THE RULE (hwtests/README.md): run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define I_MASK   0x1F801074u
#define TB(n)    (0x1F801100u + 16u * (n))
#define COUNT(n) (TB(n) + 0u)
#define MODE(n)  (TB(n) + 4u)
#define TGT(n)   (TB(n) + 8u)
#define T0B 0x10u
#define T2B 0x40u
typedef unsigned long long u64;
#define ND 64

extern "C" {
u64 race_st(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 race_st2(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 race_rg(void* at, uint32_t count, uint32_t mode, uint32_t addr);
u64 poll(uint32_t base, uint32_t stat, uint32_t bits, uint32_t turns);
void storm_int(uint32_t v, uint32_t turns);
u64 fire(const struct Shot* s);
void irq_handler();
void bios_flush();
extern uint32_t asm_begin[], asm_end[], race_st_end[], race_st2_end[], race_rg_end[];
extern volatile uint32_t irq_rec[128];
}
typedef u64 (*rfn)(void*, uint32_t, uint32_t, uint32_t);
struct Shot { rfn f; void* at; uint32_t v, mode, addr, tgt; void* warmAt; uint32_t warmMode, warm, keep; };
static uint16_t cnt[ND];

static u64 cell(rfn f, uint32_t* end, int d, uint32_t v, uint32_t addr, uint32_t mode, int cold, uint32_t tgt) {
    write16(MODE(2), 0); write16(TGT(2), 0xFFF0); write32(I_STAT, ~T2B);
    const Shot s = { f, end - d, v, mode, addr, tgt, end - ND, 0, cold ? 0u : 2u, 0 };
    if (cold) bios_flush();
    return fire(&s);
}
static void row(const char* name, rfn f, uint32_t* end, uint32_t v, uint32_t addr, uint32_t mode, int cold, uint32_t tgt) {
    char s[ND + 1]; int ones = 0;
    for (int d = 0; d < ND; d++) { const u64 r = cell(f, end, d, v, addr, mode, cold, tgt); s[d] = ((uint32_t)(r >> 32) & T2B) ? '1' : '0'; ones += s[d] == '1'; cnt[d] = (uint16_t)r; }
    s[ND] = 0;
    printf("=> %s %s %s  ones %d\n     count %u:", name, cold ? "cold  " : "cached", s, ones, cnt[0]);
    for (int d = 1; d < ND; d++) { const int q = (int)cnt[d] - (int)cnt[d - 1]; printf(q >= 0 && q < 10 ? "%d" : "(%d)", q); }
    printf("\n");
}
static void look(const char* name, uint32_t count, uint32_t mode, uint32_t addr, uint32_t tgt) {
    char s[ND + 1]; uint32_t v0 = 0;
    for (int d = 0; d < ND; d++) {
        const u64 r = cell(race_rg, race_rg_end, d, count, addr, mode, 0, tgt); const uint32_t v = (uint32_t)(r >> 32);
        s[d] = addr == I_STAT ? ((v & T2B) ? '1' : '0') : (char)('0' + ((v >> 10) & 7)); if (!d) v0 = (uint32_t)r;
    }
    s[ND] = 0; printf("=> %s %s  count at d = 0: %04x\n", name, s, (unsigned)(v0 & 0xFFFF));
}
static void lead(const char* name, int n, uint32_t clock, uint32_t mode, uint32_t count, uint32_t tgt, uint32_t bits) {
    int first[3] = { 0, 0, 0 }, none = 0; uint32_t at[8]; int num[8], kinds = 0;
    for (int i = 0; i < 129; i++) {
        write16(MODE(n), 0); write16(TGT(n), tgt); (void)read16(MODE(n)); write16(MODE(n), clock | mode); write16(COUNT(n), count); (void)read16(MODE(n)); write32(I_STAT, ~(0x10u << n));
        const u64 r = poll(TB(n), 0x10u << n, bits, 4000); const uint32_t lo = (uint32_t)r, c = (uint32_t)(r >> 32);
        if (!i) continue;                                   /* the first brings the code in */
        for (volatile int w = 0; w < (i * 7) % 13; w++) {}
        if (!lo) { none++; continue; }
        const int st = (lo & 0xFFFF) != 0, fl = (lo >> 16) != 0; first[st && fl ? 2 : st ? 1 : 0]++;
        int k = 0; while (k < kinds && at[k] != c) k++;
        if (k < 8) { if (k == kinds) { at[kinds] = c; num[kinds++] = 0; } num[k]++; }
    }
    printf("=> LEAD  %s: reached bit first %d, interrupt first %d, both %d, none %d; count", name, first[0], first[1], first[2], none);
    for (int k = 0; k < kinds; k++) printf(" %04x x %d", (unsigned)at[k], num[k]);
    printf("\n");
}
static void storm(const char* name, uint32_t bit, int turns) {
    int in[3] = { 0, 0, 0 };
    for (int i = 0; i < turns; i++) {
        write32(I_MASK, 0); irq_rec[0] = 0;
        if (bit == T2B) { write16(MODE(2), 0); write16(TGT(2), 300 + (i * 5) % 97); write16(MODE(2), 0x0050); }
        write32(I_STAT, ~bit); write32(I_MASK, bit);
        storm_int(~bit, 60000);
        write32(I_MASK, 0);
        in[irq_rec[0] == 0 ? 2 : (irq_rec[4] & bit) ? 0 : 1]++;
    }
    printf("=> STORM %s: the handler found the bit set %d, gone %d; no interrupt %d\n", name, in[0], in[1], in[2]);
}

int main() {
    printf("\ncpu/irq-race3\n");
    printf("the overflow, the slower clocks and the VBlank. No assertions.\n");
    printf("the timed code: %u bytes in one piece (under 4096: no two parts share a cache line)\n", (unsigned)((uint32_t)asm_end - (uint32_t)asm_begin));
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); uint16_t m[3]; for (int i = 0; i < 3; i++) m[i] = read16(MODE(i));
    write32(I_MASK, 0);
    volatile uint32_t* vec = (volatile uint32_t*)0x80000080;
    const uint32_t saved[4] = { vec[0], vec[1], vec[2], vec[3] }, h = (uint32_t)irq_handler;
    vec[0] = 0x3C1A0000 | ((h + 0x8000) >> 16); vec[1] = 0x275A0000 | (h & 0xFFFF); vec[2] = 0x03400008; vec[3] = 0;
    bios_flush();
    printf("\n");
    look("FLAG  target pulse  50h", 0x1000 - 40, 0x0050, MODE(2), 0x1000); look("STAT  target pulse  50h", 0x1000 - 40, 0x0050, I_STAT, 0x1000);
    look("FLAG  target toggle D0h", 0x1000 - 40, 0x00D0, MODE(2), 0x1000);
    look("FLAG  wrap   pulse  60h", 0xFFFF - 40, 0x0060, MODE(2), 0x1000); look("STAT  wrap   pulse  60h", 0xFFFF - 40, 0x0060, I_STAT, 0x1000);
    look("FLAG  wrap   toggle E0h", 0xFFFF - 40, 0x00E0, MODE(2), 0x1000); look("STAT  wrap   reset  68h", 0xFFFF - 40, 0x0068, I_STAT, 0x1000);
    look("FLAG  target reset  58h", 0x1000 - 40, 0x0058, MODE(2), 0x1000); look("FLAG  FFFFh as target 78h", 0xFFFF - 40, 0x0078, MODE(2), 0xFFFF);
    printf("\n");
    row("REMODE 50h over 50h  ", race_st2, race_st2_end, 0x0050, MODE(2), 0x0050, 0, 45); row("REMODE 0 over 50h    ", race_st2, race_st2_end, 0x0000, MODE(2), 0x0050, 0, 45);
    row("REMODE D0h over D0h  ", race_st2, race_st2_end, 0x00D0, MODE(2), 0x00D0, 0, 45); row("RECOUNT toggle D0h   ", race_st, race_st_end, 0x8000, COUNT(2), 0x00D0, 0, 45);
    printf("\n");
    static const struct { const char* w; int n; uint32_t clock; } C[] = { { "t2 system clock", 2, 0 }, { "t2 /8          ", 2, 0x0200 }, { "t0 dotclock    ", 0, 0x0100 }, { "t1 hblank      ", 1, 0x0100 } };
    for (int i = 0; i < 4; i++) {
        const uint32_t back = i ? 3 : 60; char name[48];
        sprintf(name, "%s target      ", C[i].w); lead(name, C[i].n, C[i].clock, 0x0050, 0x1000 - back, 0x1000, 0x0800);
        sprintf(name, "%s target reset", C[i].w); lead(name, C[i].n, C[i].clock, 0x0058, 0x1000 - back, 0x1000, 0x0800);
        sprintf(name, "%s wrap        ", C[i].w); lead(name, C[i].n, C[i].clock, 0x0060, 0xFFFF - back, 0x1000, 0x1000);
    }
    printf("\n");
    storm("Timer 2", T2B, 256); storm("VBlank ", 1, 128);
    vec[0] = saved[0]; vec[1] = saved[1]; vec[2] = saved[2]; vec[3] = saved[3];
    bios_flush();
    for (int i = 0; i < 3; i++) write16(MODE(i), m[i]);
    write32(I_STAT, ~0x71u);
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ncpu/irq-race3: Done.\n");
    for (;;) VSync(0);
}
