/*
 * cpu/irq-line-cd - do the 3 cycles between I_STAT and the CPU stand behind the CD's interrupt too? (2026-12-26, zero-reach; irq-line's CD row, a test of its own)
 *
 * WHY. irq-line measured Timer 2, the VBlank, the GPU and the SPU on four consoles: the handler finds its bit gone in 9 to 40% of the turns, because a store that acknowledges lands within 3 cycles behind the edge. The CD was left out there.
 *
 * WHAT IT DOES. The same storm for Getstat's INT3, 128 turns: interrupts on, a store that acknowledges I_STAT bit 2 every ~20 cycles, until the handler has run. Timer 2 in front as the control.
 * THE DRIVE: Getstat (01h) is the only command. It moves nothing. The interrupt enable is put back at the end. Every wait has an end.
 * No assertions. THE RULE (hwtests/README.md): run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define I_MASK   0x1F801074u
#define MODE(n)  (0x1F801104u + 16u * (n))
#define TGT(n)   (0x1F801108u + 16u * (n))
#define CD(o)    (0x1F801800u + (o))

extern "C" {
void storm_int(uint32_t v, uint32_t turns);
void irq_handler();
void bios_flush();
extern uint32_t asm_begin[], asm_end[];
extern volatile uint32_t irq_rec[128];
}

static void spin(int n) { for (volatile int i = 0; i < n; i++) {} }
static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static void idx(uint8_t n) { *CD0 = n; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static bool cdFlag(uint8_t want) {                 /* psx-spx's way: read again before acting; bounded */
    idx(1);
    for (int i = 0; i < 200000; i++) { const uint8_t a = read8(CD(3)) & 7; if (a == want && (read8(CD(3)) & 7) == want) return true; }
    return false;
}
static void cdAck() { idx(1); write8(CD(3), 0x1F); for (int i = 0; i < 16 && (read8(CD(0)) & 0x20); i++) { idx(1); (void)*CD1; } }

enum { T2, CDI };
static void arm(int s, int i) {
    if (s == T2) { write16(MODE(2), 0); write16(TGT(2), 300 + (i * 5) % 97); write16(MODE(2), 0x0050); }
}
static void kick(int s) {
    if (s == CDI) { command(0x01); }
}
static void done(int s) {
    if (s == CDI) { cdFlag(3); cdAck(); spin(300); }
}
static void storm(const char* name, int s, uint32_t bit, int turns) {
    int in[3] = { 0, 0, 0 };
    for (int i = -1; i < turns; i++) {                      /* turn -1 brings the code in, not counted */
        write32(I_MASK, 0); irq_rec[0] = 0;
        arm(s, i + 1);
        write32(I_STAT, ~bit);
        kick(s);
        write32(I_MASK, bit);
        storm_int(~bit, 60000);
        write32(I_MASK, 0);
        if (i >= 0) in[irq_rec[0] == 0 ? 2 : (irq_rec[4] & bit) ? 0 : 1]++;
        done(s);
    }
    printf("=> STORM %s: the handler found the bit set %d, gone %d; no interrupt %d\n", name, in[0], in[1], in[2]);
}

int main() {
    printf("\ncpu/irq-line-cd\n");
    printf("a store that acknowledges every ~20 cycles, one interrupt a turn, two sources. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); uint16_t m2 = read16(MODE(2));
    write32(I_MASK, 0);
    volatile uint32_t* vec = (volatile uint32_t*)0x80000080;
    const uint32_t saved[4] = { vec[0], vec[1], vec[2], vec[3] }, h = (uint32_t)irq_handler;
    vec[0] = 0x3C1A0000 | ((h + 0x8000) >> 16); vec[1] = 0x275A0000 | (h & 0xFFFF); vec[2] = 0x03400008; vec[3] = 0;
    bios_flush();

    storm("Timer 2     ", T2, 0x40, 256);
    idx(1); const uint8_t ie = read8(CD(3)); (void)ie;
    idx(0); const uint8_t en = read8(CD(3)) & 0x1F; cdAck(); idx(1); write8(CD(2), 0x1F);
    storm("CD Getstat  ", CDI, 0x04, 128);
    idx(1); write8(CD(2), en); idx(0);

    vec[0] = saved[0]; vec[1] = saved[1]; vec[2] = saved[2]; vec[3] = saved[3];
    bios_flush();
    write16(MODE(2), m2);
    write32(I_STAT, 0); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ncpu/irq-line-cd: Done.\n");
    for (;;) VSync(0);
}
