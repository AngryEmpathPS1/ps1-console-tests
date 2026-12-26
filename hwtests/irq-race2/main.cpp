/*
 * cpu/irq-race2 - irq-race's open ends (2026-12-25, zero-reach): when I_STAT is set, which timer writes raise an interrupt by themselves, and the masked case of the spurious interrupt
 *
 * WHY. irq-race and tmr-irq on the SCPH-1001, 5501, 7001 and 9001 (12 runs, alike cell for cell) left these open:
 *   (1) irq-race's cached READ and COUNT rows had the bit set long before the event: its fire() wrote MODE = 50h while the count stood near the target. So a MODE write that enables the interrupt while
 *       count = target raises it? Here fire() waits first, and ENABLE asks it by itself.
 *   (2) bit 10 falls 2 cycles behind bit 11 and stays low for 2; is I_STAT set at the fall or at the rise? In toggle mode there is no rise.
 *   (3) a target of 0 gives one interrupt and no second. What raises it again: a MODE write, COUNT = 0, TARGET = 0?
 *   (4) SAME at k = 65: no exception at all and both bits left, on every console. The warm-up runs had used the handler's six entries up, so something came too often there.
 *   (5) an interrupt masked by a store (I_MASK = 0) instead of acknowledged: is the handler still entered?
 *
 * WHAT IT DOES. As irq-race: Timer 2 started by its MODE store, d = 0..63 no-ops, one store or read, one event a cell, the code cached (cold where said), d = 0 first. The digits are I_STAT bit 6:
 *   READ   read at the end of the slide: target 45 in pulse, toggle and reset mode; the wrap (COUNT cannot be set in front of the slide without moving it: left out)
 *   ACKN   read ~150 cycles after a store that acknowledges bit 6: pulse and toggle
 *   ENABLE the timer runs with MODE = 0 and target 45; the store is MODE = 50h (58h, D0h); I_STAT is read ~10 cycles on: did the store raise it?
 *   TARGET the timer runs with MODE = 50h and target FFF0h; the store is TARGET = 40; read ~10 cycles on
 *   PLACE  one cell each: a store of COUNT = target - 1, target, target + 1 and of COUNT = 0, TARGET = 0, MODE = 50h / 58h with a target of 0; read ~10 cycles on
 *   ONCE   one-shot, after its interrupt: COUNT written with 0, 1000h, FFF0h on every timer: interrupts in the next two laps, and MODE behind the write
 *   SPUR   interrupts on: '.' no exception, 'a' one with the bit set at the entry, 'S' one with no unmasked bit set, a digit: more than one. The store acknowledges, or clears I_MASK
 *   SAME   k = 60..70 with every entry of the two warm runs and the timed one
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
u64 race_rd(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 race_int(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 same_int(void* m0, uint32_t, uint32_t m2, uint32_t);
u64 fire(const struct Shot* s);
void irq_handler();
void bios_flush();
extern uint32_t asm_begin[], asm_end[], race_st_end[], race_st2_end[], race_rd_end[], race_int_end[], same_int_run[];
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
static void place(const char* name, uint32_t v, uint32_t addr, uint32_t mode, uint32_t tgt) {
    printf("=> PLACE %s:", name);
    for (int i = 0; i < 3; i++) { const u64 r = cell(race_st2, race_st2_end, 8 + i, v, addr, mode, 0, tgt); printf(" %d", ((uint32_t)(r >> 32) & T2B) != 0); }
    printf("  mode then %04x\n", read16(MODE(2)));
}
static uint32_t clk; static uint16_t lastT; static int ruler;
static uint32_t now() { const uint16_t t = read16(COUNT(ruler)); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void once(int n, uint32_t mode, uint32_t v) {
    const uint32_t b = 0x10u << n;
    ruler = n == 2 ? 1 : 2; write16(MODE(ruler), 0); lastT = read16(COUNT(ruler)); clk = 0;
    write16(MODE(n), 0); write16(TGT(n), 0x4000); write16(MODE(n), mode); write32(I_STAT, ~b);
    uint32_t t = now(); while (!(read32(I_STAT) & b) && now() - t < 0x6000) {}
    (void)read16(MODE(n)); write32(I_STAT, ~b);
    write16(COUNT(n), v); const uint16_t m = read16(MODE(n)); const int at = (read32(I_STAT) & b) != 0;
    write32(I_STAT, ~b); int r = 0; t = now();
    while (now() - t < 0x1F000) if (read32(I_STAT) & b) { r++; write32(I_STAT, ~b); }
    printf("=> ONCE  t%d mode %03x COUNT = %04x: mode %04x, at once %d, in two laps %d\n", n, (unsigned)mode, (unsigned)v, m, at, r);
}
static void spur(const char* name, uint32_t v, uint32_t addr) {
    char s[ND + 1]; int spurious = 0; int32_t epc[ND]; uint32_t in[ND];
    for (int d = 0; d < ND; d++) {
        write32(I_MASK, 0); write16(MODE(2), 0); write16(TGT(2), 45); write32(I_STAT, ~T2B); irq_rec[0] = 0; write32(I_MASK, T2B);
        /* the warm runs store all ones to I_STAT: one ordinary interrupt each, so the handler is warm too */
        const Shot q = { race_int, race_int_end - d, v, 0x0050, addr, 45, race_int_end - ND, 0x0050, 2, 0 };
        fire(&q);
        write32(I_MASK, 0);
        const uint32_t n = irq_rec[0]; in[d] = irq_rec[5]; epc[d] = ((int32_t)(irq_rec[7] - (uint32_t)race_int_end)) / 4;
        s[d] = n == 0 ? '.' : n > 1 ? (char)('0' + (n > 9 ? 9 : n)) : (irq_rec[4] & T2B) ? 'a' : 'S'; spurious += s[d] == 'S';
    }
    s[ND] = 0;
    printf("=> SPUR  %s %s  S %d\n     epc", name, s, spurious);
    for (int d = 0; d < ND; d++) if (s[d] == '.') printf(" ."); else printf(" %d", (int)epc[d]);
    printf("\n     count at the entry");
    for (int d = 0; d < ND; d++) if (s[d] == '.') printf(" ."); else printf(" %u", (unsigned)in[d]);
    printf("\n");
}
static void same(int k) {
    write32(I_MASK, 0); write16(MODE(0), 0); write16(MODE(2), 0); write16(TGT(0), 100); write16(TGT(2), 96 + k); write32(I_STAT, ~(T0B | T2B)); irq_rec[0] = 0;
    write32(I_MASK, T0B | T2B);
    const Shot s = { same_int, (void*)0x0050, 0, 0x0050, 0, (uint32_t)(96 + k), (void*)0x0050, 0x0050, 2, 1 };
    const u64 v = fire(&s);
    write32(I_MASK, 0);
    printf("=> SAME  k %3d: %u", k, (unsigned)irq_rec[0]);
    for (unsigned i = 0; i < irq_rec[0] && i < 30; i++) { const volatile uint32_t* e = &irq_rec[4 + 4 * i]; printf(" [%02x %u %d]", (unsigned)(e[0] & 0x50), (unsigned)e[1], (int)(((int32_t)(e[3] - (uint32_t)same_int_run)) / 4)); }
    printf("  left %02x\n", (unsigned)((uint32_t)(v >> 32) & (T0B | T2B)));
}

int main() {
    printf("\ncpu/irq-race2\n");
    printf("when a timer's interrupt is set, which writes raise it, and the masked spurious interrupt. One event a cell, d = 0..63 nops. No assertions.\n");
    printf("the timed code: %u bytes in one piece (under 4096: no two parts share a cache line)\n", (unsigned)((uint32_t)asm_end - (uint32_t)asm_begin));
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); uint16_t m[3]; for (int i = 0; i < 3; i++) m[i] = read16(MODE(i));
    write32(I_MASK, 0);
    volatile uint32_t* vec = (volatile uint32_t*)0x80000080;
    const uint32_t saved[4] = { vec[0], vec[1], vec[2], vec[3] }, h = (uint32_t)irq_handler;
    vec[0] = 0x3C1A0000 | ((h + 0x8000) >> 16); vec[1] = 0x275A0000 | (h & 0xFFFF); vec[2] = 0x03400008; vec[3] = 0;
    bios_flush();
    for (int pass = 0; pass < 2; pass++) {
        printf("\npass %d\n", pass);
        row("READ   pulse  50h", race_rd, race_rd_end, 0, 0, 0x0050, 0, 45);
        row("READ   toggle D0h", race_rd, race_rd_end, 0, 0, 0x00D0, 0, 45);
        row("READ   reset  58h", race_rd, race_rd_end, 0, 0, 0x0058, 0, 45);
        row("READ   pulse  50h", race_rd, race_rd_end, 0, 0, 0x0050, 1, 130);
        row("ACKN   pulse  50h", race_st, race_st_end, ~T2B, I_STAT, 0x0050, 0, 45);
        row("ACKN   toggle D0h", race_st, race_st_end, ~T2B, I_STAT, 0x00D0, 0, 45);
        row("COUNT  pulse  50h", race_st, race_st_end, 0x8000, COUNT(2), 0x0050, 0, 45);
        row("ENABLE pulse  50h", race_st2, race_st2_end, 0x0050, MODE(2), 0x0000, 0, 45);
        row("ENABLE toggle D0h", race_st2, race_st2_end, 0x00D0, MODE(2), 0x0000, 0, 45);
        row("ENABLE reset  58h", race_st2, race_st2_end, 0x0058, MODE(2), 0x0008, 0, 45);
        row("TARGET pulse  50h", race_st2, race_st2_end, 40, TGT(2), 0x0050, 0, 0xFFF0);
        spur("acknowledge", ~T2B, I_STAT);
        spur("I_MASK = 0 ", 0, I_MASK);
    }
    printf("\n");
    place("COUNT = 0FFFh, target 1000h", 0x0FFF, COUNT(2), 0x0050, 0x1000);
    place("COUNT = 1000h, target 1000h", 0x1000, COUNT(2), 0x0050, 0x1000);
    place("COUNT = 1001h, target 1000h", 0x1001, COUNT(2), 0x0050, 0x1000);
    place("COUNT = FFFFh, FFFFh's bit ", 0xFFFF, COUNT(2), 0x0060, 0x1000);
    place("COUNT = 0,     target 0    ", 0, COUNT(2), 0x0050, 0);
    place("TARGET = 0,    count runs  ", 0, TGT(2), 0x0050, 0xFFF0);
    place("MODE = 50h,    target 0    ", 0x0050, MODE(2), 0x0000, 0);
    place("MODE = 58h,    target 0    ", 0x0058, MODE(2), 0x0000, 0);
    place("MODE = 58h over 58h, tgt 0 ", 0x0058, MODE(2), 0x0008, 0);
    printf("\n");
    for (int n = 0; n < 3; n++) { once(n, 0x0010, 0x0000); once(n, 0x0010, 0x1000); once(n, 0x0010, 0xFFF0); once(n, 0x0090, 0x1000); once(n, 0x0030, 0x5000); }
    printf("\nSAME (every entry: the two warm runs' and the timed one's; [I_STAT, Timer 2 behind it, EPC])\n");
    for (int k = 60; k <= 70; k++) same(k);
    vec[0] = saved[0]; vec[1] = saved[1]; vec[2] = saved[2]; vec[3] = saved[3];
    bios_flush();
    for (int i = 0; i < 3; i++) write16(MODE(i), m[i]);
    write32(I_STAT, ~0x71u);
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ncpu/irq-race2: Done.\n");
    for (;;) VSync(0);
}
