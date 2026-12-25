/*
 * gte/gte-write-slot - does a GTE write land early because the fetch BEHIND the read misses? The read in a branch's delay slot. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/gte-write-cold: two instructions behind a GTE write a read sees the old value, except as the last word of its line with the next line missing. Is it the read's place, or the stalled fetch behind it?
 * In a delay slot the fetch behind the read is the branch's TARGET, wherever the read stands.
 *
 * WHAT IT DOES. slot: write W ; b target ; read X in the slot.   str: write W ; nop ; X, straight on.   P = the word of X in its line, 0..3. Everything cached first; then the line of the target (slot) or the line behind X's (str) is put out of the cache.
 *   Columns: miss (that line out), hit (all cached). o old, n new, ? neither (the value behind it). For str with P 0-2 the line behind is not the next fetch, so miss and hit ask the same thing there.
 * Registers: data VZ0, RGBC, LZCS (read as LZCR) by mtc2 / mfc2; control R11R12, H, FLAG by ctc2 / cfc2. Interrupts off.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js gte-write-slot`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" { void ip_flush(void); void cop2_on(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".global cop2_on\ncop2_on:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(256)));
static uint32_t far_[2048] __attribute__((aligned(4096)));
typedef uint32_t (*Fn)(uint32_t oldv, uint32_t newv);
/* runs a return whose line has the same cache index as w: w's line goes out */
static void evict(uint32_t* w) {
    uint32_t* q = far_ + (((uint32_t)w & 0xFFF) >> 2);
    q[0] = 0x03E00008u; q[1] = 0;
    ((void (*)(void))q)();
}
struct Reg { const char* name; int ctl, w, r; uint32_t ov, nv, oread, nread; };
static const Reg REGS[] = {
    { "VZ0 ", 0, 1, 1, 0x11, 0x22, 0x11, 0x22 }, { "RGBC", 0, 6, 6, 0x11, 0x22, 0x11, 0x22 }, { "LZCS", 0, 30, 31, 0x00FFFFFFu, 0x0000FFFFu, 8, 16 },
    { "R11 ", 1, 0, 0, 0x00110012u, 0x00230024u, 0x00110012u, 0x00230024u }, { "H   ", 1, 26, 26, 0x11, 0x22, 0x11, 0x22 }, { "FLAG", 1, 31, 31, 0x1000, 0x00080000u, 0x1000, 0x00080000u },
};
static uint32_t WR(const Reg& g, int rt) { return (g.ctl ? 0x48C00000u : 0x48800000u) | ((uint32_t)rt << 16) | ((uint32_t)g.w << 11); }
static uint32_t RD(const Reg& g) { return (g.ctl ? 0x48400000u : 0x48000000u) | (2u << 16) | ((uint32_t)g.r << 11); }

/* X stands at word 24 + p; returns the word whose line is to be put out */
static int gen(const Reg& g, int slot, int p) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    const int x = 24 + p;
    code[0] = WR(g, 4);
    code[x - 2] = WR(g, 5);
    code[x] = RD(g);
    if (slot) { code[x - 1] = 0x10000000u | (uint32_t)(44 - x); code[44 + 4] = 0x03E00008u; return 44; }   /* b word 44 */
    code[x + 8] = 0x03E00008u;
    return 28;
}
static char letter(const Reg& g, uint32_t v) { return v == g.oread ? 'o' : v == g.nread ? 'n' : '?'; }

int main() {
    printf("\ngte/gte-write-slot\n");
    printf("Write, one instruction, read of a GTE register; the read at word P: o old, n new: miss, hit.\n");
    printf("No assertions - compare against your emulator.\n\n");
    for (int slot = 1; slot >= 0; slot--) for (unsigned r = 0; r < sizeof(REGS) / sizeof(REGS[0]); r++) for (int p = 0; p < 4; p++) {
        const Reg& g = REGS[r];
        EnterCriticalSection();
        cop2_on();
        const int t = gen(g, slot, p);
        ip_flush();
        ((Fn)code)(g.ov, g.nv);
        evict(code + t);
        const uint32_t m = ((Fn)code)(g.ov, g.nv);
        const uint32_t h = ((Fn)code)(g.ov, g.nv);
        ExitCriticalSection();
        printf("  %s %s P %d  %c %c", slot ? "slot" : "str ", g.name, p, letter(g, m), letter(g, h));
        if (letter(g, m) == '?' || letter(g, h) == '?') printf("  %08X %08X", (unsigned)m, (unsigned)h);
        printf("\n");
    }
    printf("\ngte/gte-write-slot: Done.\n");
    for (;;) VSync(0);
}
