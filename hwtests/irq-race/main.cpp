/*
 * cpu/irq-race - an interrupt's edge against the store that acknowledges it, and two interrupts in one cycle (2026-12-25, zero-reach; experiments/findings2/time/WORK.md 4 and 5)
 *
 * WHY. No console log measures the interrupt controller itself. A lost interrupt hangs a game (a wait that never ends), a doubled one runs a handler twice. Every emulator lets the edge win when both
 * fall in one cycle (src, DuckStation, PCSX-Redux by construction; the MiSTer core ORs the edge in behind the AND); nobody has looked.
 *
 * WHAT IT DOES. Timer 2 on the system clock is started by its MODE store (target interrupt, no reset: one event in 65,536 cycles), a slide of d = 0..63 nops follows, then ONE store, and I_STAT is read
 * ~150 cycles later. Interrupts off in the CPU unless said. One event a cell; a character per d. "cached": the code has just run once. "cold": the instruction cache was flushed first.
 *   READ   no store: I_STAT bit 6 read at the end of the slide. The first d with a 1 is where a read sees the edge.
 *   COUNT  the store is 8000h to Timer 2's COUNTER: 0 = it came before the target was reached (the ruler for "when does an on-die store take effect")
 *   ACKP   bit 6 already set, the store clears it: 1 = the new edge came after the store and was kept; 0 = store after the edge
 *   ACKN   the same with bit 6 clear before
 *   ONES   the store is FFFFFFFFh, which acknowledges nothing: 1 at every d, or a store can swallow an edge
 *   OTHER  the store clears another timer's bit only: the same
 *   MASK   the store is to I_MASK: a control on another register of the controller
 * then the count read right behind the store at each d (first value, then the steps).
 *   SPUR   ACKN with the interrupt unmasked and the CPU's interrupts ON: a letter per d. '.' = no exception; 'a' = one, with the bit set at the handler's entry; 'S' = one with NO unmasked bit set (the
 *          store had taken it away: a spurious interrupt); '2' and up = more than one exception. Then EPC (in words from the store) and I_STAT at the entry.
 *   SAME   Timer 0 and Timer 2, both unmasked, targets k cycles apart; the handler acknowledges the lowest bit alone. Per k: entries, then I_STAT at each entry, Cause bit 10, EPC.
 *   STORM  stores of FFFFFFFFh to I_STAT back to back (and, as a control, reads) for 320 lines: is the VBlank there after it? 40 frames. The same over 1,000 Timer 2 events.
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
u64 race_rd(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 race_int(void* at, uint32_t v, uint32_t mode, uint32_t addr);
u64 same_int(void* m0, uint32_t, uint32_t m2, uint32_t);
u64 fire(const struct Shot* s);
extern uint32_t asm_begin[], asm_end[];
void storm_st(uint32_t addr, uint32_t v, uint32_t turns);
void storm_rd(uint32_t addr, uint32_t v, uint32_t turns);
void irq_handler();
void bios_flush();
extern uint32_t race_st_end[], race_rd_end[], race_int_end[], same_int_run[];
extern volatile uint32_t irq_rec[32];
}
typedef u64 (*rfn)(void*, uint32_t, uint32_t, uint32_t);
struct Shot { rfn f; void* at; uint32_t v, mode, addr, tgt; void* warmAt; uint32_t warmMode, warm; };
static uint16_t cnt[ND]; static uint32_t ent[ND], epc[ND];

/* one cell: bit 6 brought to `pre`, the target set, the code cached or cold, and the event */
static u64 cell(rfn f, uint32_t* end, int d, uint32_t v, uint32_t addr, int pre, int cold, uint32_t tgt) {
    write16(TGT(2), 4); write16(MODE(2), 0x0050);
    for (int i = 0; i < 200; i++) if (read32(I_STAT) & T2B) break;
    write16(MODE(2), 0); write16(TGT(2), 0xFFF0); if (!pre) write32(I_STAT, ~T2B);
    const Shot s = { f, end - d, v, 0x0050, addr, tgt, end - ND, 0, cold ? 0u : 2u };       /* warm: the whole slide twice, the timer without an interrupt */
    if (cold) bios_flush();
    return fire(&s);
}
static void counts() {
    printf("     count %u:", cnt[0]);
    for (int d = 1; d < ND; d++) { const int s = (int)cnt[d] - (int)cnt[d - 1]; printf(s >= 0 && s < 10 ? "%d" : "(%d)", s); }
    printf("\n");
}
static void row(const char* name, rfn f, uint32_t* end, uint32_t v, uint32_t addr, int pre, int cold, int withCounts) {
    const uint32_t tgt = cold ? 130 : 45, m = read32(I_MASK); int lost = 0; char s[ND + 1];
    for (int d = 0; d < ND; d++) { const u64 r = cell(f, end, d, v, addr, pre, cold, tgt); write32(I_MASK, m); s[d] = ((uint32_t)(r >> 32) & T2B) ? '1' : '0'; lost += s[d] == '0'; cnt[d] = (uint16_t)r; }
    s[ND] = 0;
    printf("=> %s %s %s  zeros %d\n", name, cold ? "cold  " : "cached", s, lost);
    if (withCounts) counts();
}

static void spur(int cold) {
    char s[ND + 1]; int spurious = 0, twice = 0;
    for (int d = 0; d < ND; d++) {
        write16(MODE(2), 0); write16(TGT(2), 200); write32(I_STAT, ~T2B); write32(I_MASK, T2B);
        const Shot s1 = { race_int, race_int_end - d, ~T2B, 0x0050, I_STAT, cold ? 170u : 45u, race_int_end - ND, 0x0050, cold ? 0u : 2u };   /* warm: one ordinary interrupt each, so the handler too */
        if (cold) bios_flush();
        fire(&s1);
        write32(I_MASK, 0);
        const uint32_t n = irq_rec[0]; ent[d] = irq_rec[4]; epc[d] = irq_rec[7];
        s[d] = n == 0 ? '.' : n > 1 ? (char)('0' + (n > 9 ? 9 : n)) : (irq_rec[4] & T2B) ? 'a' : 'S';
        spurious += s[d] == 'S'; twice += n > 1;
    }
    s[ND] = 0;
    printf("=> SPUR  %s %s  spurious %d, more than one %d\n     epc", cold ? "cold  " : "cached", s, spurious, twice);
    for (int d = 0; d < ND; d++) { if (s[d] == '.') printf(" ."); else printf(" %d", (int)(((int32_t)(epc[d] - (uint32_t)race_int_end)) / 4)); }
    printf("\n");
}

static void same(int k) {
    write16(MODE(0), 0); write16(MODE(2), 0); write16(TGT(0), 100); write16(TGT(2), 96 + k); write32(I_STAT, ~(T0B | T2B));
    write32(I_MASK, T0B | T2B);
    const Shot s = { same_int, (void*)0x0050, 0, 0x0050, 0, (uint32_t)(96 + k), (void*)0x0050, 0x0050, 2 };
    const u64 v = fire(&s);
    write32(I_MASK, 0);
    printf("=> SAME  k %3d: %u", k, (unsigned)irq_rec[0]);
    for (unsigned i = 0; i < irq_rec[0] && i < 4; i++) {
        const volatile uint32_t* e = &irq_rec[4 + 4 * i];
        printf("  [%02x at %u cause %u epc %d]", (unsigned)(e[0] & 0x50), (unsigned)e[1], (unsigned)((e[2] >> 10) & 1), (int)(((int32_t)(e[3] - (uint32_t)same_int_run)) / 4));
    }
    printf("  left %02x\n", (unsigned)((uint32_t)(v >> 32) & (T0B | T2B)));
}

/* storms of 500 turns until 300 hblanks have gone by (a frame has 263 or 314); between two storms about 40 cycles without one */
static void storming(void (*f)(uint32_t, uint32_t, uint32_t), uint32_t lines) {
    write16(MODE(1), 0x0100);
    for (int i = 0; i < 20000 && read16(COUNT(1)) < lines; i++) f(I_STAT, 0xFFFFFFFFu, 500);
}
static int waitVbl() { write32(I_STAT, ~1u); for (int i = 0; i < 400000; i++) if (read32(I_STAT) & 1) return 1; return 0; }
static void storms() {
    typedef void (*sfn)(uint32_t, uint32_t, uint32_t);
    for (int w = 0; w < 2; w++) {
        const sfn f = w ? storm_rd : storm_st; int seen = 0, ok = waitVbl();
        for (int i = 0; ok && i < 40; i++) { write32(I_STAT, ~1u); storming(f, 320); if (read32(I_STAT) & 1) seen++; }
        printf("=> STORM %s VBlank: %d of 40 frames seen%s\n", w ? "reads " : "stores", seen, ok ? "" : "  (no VBlank at all)");
        int t2 = 0;
        for (int i = 0; i < 1000; i++) { write16(MODE(2), 0); write16(TGT(2), 200 + i % 97); write32(I_STAT, ~T2B); write16(MODE(2), 0x0050); f(I_STAT, 0xFFFFFFFFu, 40); if (read32(I_STAT) & T2B) t2++; }
        printf("=> STORM %s Timer 2: %d of 1000 events seen\n", w ? "reads " : "stores", t2);
    }
}

int main() {
    printf("\ncpu/irq-race\n");
    printf("an interrupt's edge against the store that acknowledges it, a cycle at a time. One event a cell, d = 0..63 nops. No assertions.\n");
    printf("the timed code: %u bytes in one piece (under 4096: no two parts share a cache line)\n", (unsigned)((uint32_t)asm_end - (uint32_t)asm_begin));
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); const uint16_t m0 = read16(MODE(0)), m1 = read16(MODE(1)), m2 = read16(MODE(2));
    write32(I_MASK, 0);
    volatile uint32_t* vec = (volatile uint32_t*)0x80000080;
    const uint32_t saved[4] = { vec[0], vec[1], vec[2], vec[3] }, h = (uint32_t)irq_handler;
    vec[0] = 0x3C1A0000 | ((h + 0x8000) >> 16); vec[1] = 0x275A0000 | (h & 0xFFFF); vec[2] = 0x03400008; vec[3] = 0;
    bios_flush();
    for (int pass = 0; pass < 2; pass++) for (int cold = 0; cold < 2; cold++) {
        printf("\npass %d\n", pass);
        row("READ ", race_rd, race_rd_end, 0, 0, 0, cold, 1);
        row("COUNT", race_st, race_st_end, 0x8000, COUNT(2), 0, cold, 0);
        row("ACKP ", race_st, race_st_end, ~T2B, I_STAT, 1, cold, 1);
        row("ACKN ", race_st, race_st_end, ~T2B, I_STAT, 0, cold, 0);
        row("ONES ", race_st, race_st_end, 0xFFFFFFFFu, I_STAT, 0, cold, 0);
        row("OTHER", race_st, race_st_end, ~T0B, I_STAT, 0, cold, 0);
        row("MASK ", race_st, race_st_end, 0, I_MASK, 0, cold, 0);
        spur(cold);
    }
    printf("\nSAME (Timer 0's target 100, Timer 2's 96 + k, Timer 2 started one store later)\n");
    for (int k = -12; k <= 100; k++) same(k);
    printf("\n");
    storms();
    vec[0] = saved[0]; vec[1] = saved[1]; vec[2] = saved[2]; vec[3] = saved[3];
    bios_flush();
    write16(MODE(0), m0); write16(MODE(1), m1); write16(MODE(2), m2);
    write32(I_STAT, ~(T0B | T2B | 1u));
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ncpu/irq-race: Done.\n");
    for (;;) VSync(0);
}
