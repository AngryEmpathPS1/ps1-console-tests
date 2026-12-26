/*
 * cartrom/modes.inc - cart ROM v4: THE BOOT MODES and the harness that runs a program from the cart.
 * Included by rom.c between the Pre-Boot frame's helpers and pre_main (it needs link_t, the rec_* writers, clk and the pad), so it
 * is one translation unit with it: no data, no BSS (rom.ld), every wait bounded.
 *
 * HOW A MODE IS CHOSEN (the boot modes): at Pre-Boot, before anything is sent, the pad in port 1 is read by hand.
 * SELECT held with one more button names the mode (MODE_PAD below). Without a pad, or for a rack with nobody at it, RAM 48h can
 * carry it: 2400A0mmh is `addiu zero, zero, A0mm` - the debug-vector stub's delay-slot nop, so it executes as a nop - written by
 * tools/cartmode.js's program before a soft reset or RESET, and only believed when the marker at 4Ch says RAM was kept. It is
 * one-shot: the stub's third word is written back to a plain nop at the end of Pre-Boot. The mode (and whether the PAD chose it)
 * goes into the cold block's STAGE record (word 3), the one thing the break's handler reads to know which boot this is.
 *
 * A mode picked by the pad is still held at the break, ~4 s later: that is not the escape (rom.c brk_main).
 */

/* ---- the pad in port 1, by hand (the kernel's pad driver is not running at Pre-Boot or at the shell's entry) ---- */
static int joy_byte(uint32_t out, uint32_t *in, int ack) {
    uint32_t n;
    for (n = 0; !(R16(JOY_STAT) & 1); n++) if (n > 2000) return 0;      /* TX ready */
    R8(JOY_DATA) = (uint8_t)out;
    for (n = 0; !(R16(JOY_STAT) & 2); n++) if (n > 2000) return 0;      /* the byte back */
    *in = R8(JOY_DATA);
    if (!ack) return 1;
    /* /ACK from the pad (another byte wanted) is a pulse of a few microseconds - shorter than a pass of this loop from the
     * cart - so it is caught by the latch it sets (JOY_STAT bit 9, with JOY_CTRL bit 12 on), not by its level (bit 7) */
    for (n = 0; !(R16(JOY_STAT) & 0x200); n++) if (n > 2000) return 0;
    R16(JOY_CTRL) = R16(JOY_CTRL) | 0x10;                                /* the latch reset */
    return 1;
}
/* The buttons held, as a mask (bit 0 SELECT, 3 START, 4 UP, 5 RIGHT, 6 DOWN, 7 LEFT, 8 L2, 9 R2, 10 L1, 11 R1, 12 TRIANGLE,
 * 13 CIRCLE, 14 CROSS, 15 SQUARE); 0 when none, and the return says whether a PAD answered: every byte acknowledged, an ID byte
 * with a type (high nibble) and the 5Ah that follows it (2026-11-25, seen on our console:
 * the SCPH-1000's cart missed its break on several boots and booted 5 of 5 once the pad and card were pulled and put back - a
 * device stuck on SIO0 answering garbage read as a button held). *raw: id | 5Ah byte << 8 | b0 << 16 | b1 << 24, as read. */
static int pad_read(uint32_t *mask, uint32_t *raw) {
    uint32_t b0 = 0xFF, b1 = 0xFF, id = 0, z = 0, x = 0;
    R16(JOY_CTRL) = 0x0040; R16(JOY_MODE) = 0x000D; R16(JOY_BAUD) = 0x0088;   /* reset, 8-bit MUL1, ~250 kHz (the kernel's) */
    R16(JOY_CTRL) = 0x1003;                                                  /* TX on, port 1 selected, /ACK latched */
    for (volatile int d = 0; d < 200; d++) {}                                /* the select's settling */
    int ok = joy_byte(0x01, &x, 1) && joy_byte(0x42, &id, 1) && joy_byte(0x00, &z, 1) && joy_byte(0x00, &b0, 1) && joy_byte(0x00, &b1, 0);
    R16(JOY_CTRL) = 0x0000;                                                  /* deselected */
    R32(0x1F801070u) = ~0x80u;                                               /* I_STAT: the /ACK's IRQ7 acknowledged, for the kernel */
    *raw = (id & 0xFF) | (z & 0xFF) << 8 | (b0 & 0xFF) << 16 | (b1 & 0xFF) << 24;
    ok = ok && (id & 0xF0) && (z & 0xFF) == 0x5A;
    *mask = ok ? (~(b0 | (b1 << 8)) & 0xFFFFu) : 0;
    return ok;
}
static int pad_mask(uint32_t *mask) { uint32_t r; return pad_read(mask, &r); }
/* The break's escape: held only when two reads agree on the same buttons. Both reads go to BDA and BDAM (free storage outside a
 * hook, rom.c's ARMING note), which the break frame shows (snap_brk reads COP0 after this) - but the BIOS's reset code zeroes the
 * debug registers before Pre-Boot (BFC00358h-BFC00390h on BIOS 1.0 and 2.1: DCIC, BPC, BDA, JUMPDEST, BDAM, BPCM), so a missed
 * break's reads cannot ride COP0 to the next boot. They go to RAM as well: PADREC, a ring of the last 8 breaks by the boot count
 * (RAM 4Ch's marker), each slot 'AEPD' | count, read 1, read 2, the verdict (escaped << 8 | read 2 ok << 1 | read 1 ok), twice -
 * at 20F00h and 1EFF00h, two places a survey on an emulator found kept from a RESET or the soft reset
 * through the BIOS to the break. A RESET after a missed break keeps it; a power cycle does not. On the SCPH-1000 the 20F00h ring
 * kept all 12 boots read (our logs); the 1EFF00h copy reads empty once
 * the runner is up (it reuses that RAM).
 * ESC_COMBO, L1 + R1 (since
 * 2026-11-25): ANY button used to skip the runner, and the SCPH-1000's pad has an X that sticks - boots 14 and 16 of that log
 * read X down (41 5A FF BF) at the break and booted the BIOS. No boot mode is L1 + R1 without SELECT (MODE_PAD), so Pre-Boot
 * leaves it alone; other buttons held with it do not matter. */
#define ESC_COMBO ((1u << 10) | (1u << 11))
#define PADREC_A 0xA0020F00u
#define PADREC_B 0xA01EFF00u
static void padrec(uint32_t r1, uint32_t r2, uint32_t verdict) {
    const uint32_t n = R32(0xA000004Cu) & 0xFFFF, s = (n & 7) * 16;
    for (int k = 0; k < 2; k++) {
        volatile uint32_t *p = (volatile uint32_t *)((k ? PADREC_B : PADREC_A) + s);
        p[0] = 0x41450000u | n; p[1] = r1; p[2] = r2; p[3] = 0x44500000u | verdict;   /* 'AE' | count ... 'PD' | verdict */
    }
}
/* More of this boot's story in its slot's verdict word (the runner's copy, rom.c): the slot is this boot's own, started fresh when the
 * pad was not read (a mode the pad chose skips pad_held). Verdict bits: 0-1 the reads acked, 8 escaped, 4-7 the runner copy's extra
 * tries, 9 the copy still different after them. */
static void padrec_note(uint32_t bits) {
    const uint32_t n = R32(0xA000004Cu) & 0xFFFF, s = (n & 7) * 16;
    for (int k = 0; k < 2; k++) {
        volatile uint32_t *p = (volatile uint32_t *)((k ? PADREC_B : PADREC_A) + s);
        if (p[0] != (0x41450000u | n)) { p[0] = 0x41450000u | n; p[1] = 0; p[2] = 0; p[3] = 0x44500000u; }
        p[3] |= bits;
    }
}
static int pad_held(void) {
    uint32_t m1, m2, r1, r2;
    const int a = pad_read(&m1, &r1);
    for (volatile int d = 0; d < 2000; d++) {}                               /* the select high between the two */
    const int b = pad_read(&m2, &r2);
    const int held = a && b && (m1 & ESC_COMBO) == ESC_COMBO && (m2 & ESC_COMBO) == ESC_COMBO;
    MTC0(5, r1); MTC0(9, r2);
    padrec(r1, r2, (uint32_t)held << 8 | (uint32_t)b << 1 | (uint32_t)a);
    return held;
}

enum { MODE_NORMAL = 0, MODE_START, MODE_CDNONE, MODE_CDSPIN, MODE_K902, MODE_PROBE_RAM, MODE_PROBE_CART, MODE_WARM, MODE_LINESIG,
       MODE_LINK, MODE_EXPWIN, MODE_NODRAWS, MODE_STARTCOLD, MODE_CLOCK, MODE_COUNT };
#define MODE_WORD   0x2400A000u     /* RAM 48h: addiu $zero, $zero, A0im: i the CART START test (0-3), m the mode */
#define MODE_DBLBIT 0x100000u        /* the mode word's bit 20: CART START test 4's program comes over the DB-25 (v5) */
#define MODE_PADBIT 0x100u          /* the cold block's mode word: the pad chose it; bits 16-19 the CART START test, 24-25 WARM at Pre-Boot */
static const uint8_t MODE_PAD[13][2] = {   /* SELECT + the button (its bit in pad_mask) -> the mode */
    { 10, MODE_START }, { 11, MODE_CDNONE }, { 8, MODE_CDSPIN }, { 9, MODE_K902 }, { 12, MODE_PROBE_RAM }, { 13, MODE_PROBE_CART },
    { 14, MODE_WARM }, { 15, MODE_LINESIG }, { 4, MODE_LINK }, { 6, MODE_EXPWIN }, { 7, MODE_NODRAWS }, { 2, MODE_STARTCOLD }, { 3, MODE_CLOCK },
};
/* CART START's test (payload TST0-TST3): the d-pad held with it - none 0, UP 1, RIGHT 2, DOWN 3 (LEFT 0) - or the mode word's i */
static uint32_t start_test_of_pad(uint32_t m) { return (m & 0x10) ? 1 : (m & 0x20) ? 2 : (m & 0x40) ? 3 : 0; }
static uint32_t mode_of_pad(uint32_t m) {
    if (!(m & 1)) return MODE_NORMAL;
    for (int i = 0; i < 13; i++) if (m & (1u << MODE_PAD[i][0])) return MODE_PAD[i][1];
    return MODE_NORMAL;
}

/* ---- the payload directory (tools/cartbuild.js) and the harness: a PS-X EXE from the cart, run in RAM under the runner's hooks ---- */
#define PL_ID(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))
static uint32_t pl_sha4(uint32_t id) {   /* the first 4 bytes of the payload's sha1, as the directory keeps them */
    const volatile uint32_t *d = (const volatile uint32_t *)(IDENT_ROM + 0x40);
    for (int i = 0; i < 11; i++) if (d[2 + 4 * i] == id) return d[5 + 4 * i];
    return 0;
}
static int pl_find(uint32_t id, uint32_t *addr, uint32_t *size) {
    const volatile uint32_t *d = (const volatile uint32_t *)(IDENT_ROM + 0x40);
    if (d[0] != PL_ID('A', 'E', 'P', 'A') || d[1] != PL_ID('Y', 'L', 'D', '1')) return 0;
    for (int i = 0; i < 11; i++) {
        const uint32_t k = d[2 + 4 * i];
        if (k == 0 || k == 0xFFFFFFFFu) break;
        if (k == id) { *addr = d[3 + 4 * i]; *size = d[4 + 4 * i]; return 1; }
    }
    return 0;
}
/* The harness's state is at A017F000h, between the runner's log (80140000h-8017FFFFh) and the runner (80180000h): nothing is
 * static in the ROM. The runner's own log place is the program's here too; the real runner starts after, with its own. */
typedef struct { uint32_t jb[12]; uint32_t n, cap, log, lineStart, sv[4]; } pls_t;
#define PLS_ADDR 0xA017F000u
#define PLS ((volatile pls_t *)PLS_ADDR)
extern int pl_setjmp(volatile uint32_t *jb);
extern void pl_longjmp(volatile uint32_t *jb, int v);
extern void pl_call(uint32_t pc, uint32_t sp, uint32_t gp);
extern volatile uint32_t *pl_b0table(void);
extern void pl_flush(void);

/* The line just ended, the runner's own test (hwtests/runner/main.cpp endLine): "Done." or "Done", alone or after "name: ". */
static int pl_endline(volatile uint8_t *log, uint32_t a, uint32_t e, uint32_t cap) {
    if (e > cap) return 0;
    while (e > a && (log[e - 1] == '\r' || log[e - 1] == ' ')) e--;
    const uint32_t len = e - a;
    if (len >= 5 && log[e - 5] == 'D' && log[e - 4] == 'o' && log[e - 3] == 'n' && log[e - 2] == 'e' && log[e - 1] == '.')
        return len == 5 || (len >= 7 && log[e - 6] == ' ' && log[e - 7] == ':');
    return len == 4 && log[e - 4] == 'D' && log[e - 3] == 'o' && log[e - 2] == 'n' && log[e - 1] == 'e';
}
static int pl_putchar(int c) {
    volatile pls_t *s = PLS;
    volatile uint8_t *log = (volatile uint8_t *)s->log;
    const uint32_t n = s->n;
    if (n < s->cap) log[n] = (uint8_t)c;
    s->n = n + 1;
    if (c == '\n') {
        const int done = pl_endline(log, s->lineStart, n, s->cap);
        s->lineStart = n + 1;
        if (done) { MTC0(12, MFC0(12) & ~1u); pl_longjmp(s->jb, 1); }
    }
    return c;
}
static int pl_puts(const char *p) {
    if (!p) p = "<NULL>";
    while (*p) pl_putchar((uint8_t)*p++);
    return 0;
}
/* Run the PS-X EXE at `exe` (a cart address): its text to its load address, BSS zeroed, putchar / puts hooked (A(3Ch) / B(3Dh),
 * A(3Eh) / B(3Fh), the runner's four) when the kernel is up, the I-cache invalidated, interrupts off, then called on its own
 * stack (the header's, or 801E0000h: not near the shell's, where this handler's saved registers sit). With the kernel up, its 64 KB
 * (RAM 0-FFFFh) is kept at 80130000h - where the runner keeps its own copy - and put back after. Returns 1 it printed Done,
 * 2 main returned, 0 not an EXE. The program's printed text is at `logaddr`, its length in PLS->n (capped at `cap`). */
#define PL_KERNEL 1u    /* the kernel is up: its A / B hooks, its RAM kept and put back */
#define PL_NOFLUSH 2u   /* leave the I-cache as found (CART START COLD) */
static int pl_run(uint32_t exe, uint32_t logaddr, uint32_t cap, uint32_t flags, void (*prep)(void)) {
    const uint32_t kernel = flags & PL_KERNEL;
    const volatile uint8_t *x = (const volatile uint8_t *)exe;
    static const char MAGIC[] = "PS-X EXE";
    for (int i = 0; i < 8; i++) if (x[i] != (uint8_t)MAGIC[i]) return 0;
    const uint32_t pc0 = rd32(x + 0x10), gp0 = rd32(x + 0x14), t_addr = rd32(x + 0x18), t_size = rd32(x + 0x1C);
    const uint32_t b_addr = rd32(x + 0x28), b_size = rd32(x + 0x2C), s_addr = rd32(x + 0x30), s_size = rd32(x + 0x34);
    if (t_size > 0x40000 || (t_addr & 3) || (t_size & 3)) return 0;
    volatile pls_t *s = PLS;
    s->n = 0; s->cap = cap; s->log = logaddr; s->lineStart = 0;
    if (kernel) { volatile uint32_t *k = (volatile uint32_t *)0xA0000000u, *sv = (volatile uint32_t *)0xA0130000u;   /* the kernel's 64 KB, as the runner keeps it: a program may write over the vectors (exp-window's does) */
        for (uint32_t i = 0; i < 0x4000; i++) sv[i] = k[i]; }
    volatile uint32_t *d = (volatile uint32_t *)t_addr;
    for (uint32_t i = 0; i < t_size; i += 4) d[i >> 2] = rd32(x + 0x800 + i);
    volatile uint32_t *z = (volatile uint32_t *)b_addr;
    for (uint32_t i = 0; b_addr && i < b_size; i += 4) z[i >> 2] = 0;
    volatile uint32_t *a = (volatile uint32_t *)0x80000200, *b = 0;
    if (kernel) {
        b = pl_b0table();
        s->sv[0] = a[0x3C]; s->sv[1] = b[0x3D]; s->sv[2] = a[0x3E]; s->sv[3] = b[0x3F];
        a[0x3C] = (uint32_t)pl_putchar; b[0x3D] = (uint32_t)pl_putchar; a[0x3E] = (uint32_t)pl_puts; b[0x3F] = (uint32_t)pl_puts;
    }
    if (prep) prep();
    if (!(flags & PL_NOFLUSH)) pl_flush();
    MTC0(12, MFC0(12) & ~1u);
    const int r = pl_setjmp(s->jb);
    if (r == 0) pl_call(pc0, s_addr ? s_addr + s_size : 0x801E0000u, gp0);
    MTC0(12, MFC0(12) & ~1u);
    if (kernel) { a[0x3C] = s->sv[0]; b[0x3D] = s->sv[1]; a[0x3E] = s->sv[2]; b[0x3F] = s->sv[3]; }
    if (kernel) { volatile uint32_t *k = (volatile uint32_t *)0xA0000000u, *sv = (volatile uint32_t *)0xA0130000u;
        for (uint32_t i = 0; i < 0x4000; i++) k[i] = sv[i]; }
    if (!(flags & PL_NOFLUSH)) pl_flush();
    return r;
}

/* ---- where a mode's results are kept for a job with no bridge: the scratchpad's low 768 bytes (the Pre-Boot frame has sent
 * the power-on scratchpad by then; the BIOS does not touch it, v2's cold block: 192 of 192 words equal at the break), copied at
 * the break to RAM at COLD_RAM + 1500h for the runner's 'M' (80191500h, 768 bytes) ---- */
#define SAVE_PAD  0x1F800000u
#define SAVE_RAM  (COLD_RAM + 0x1500u)
#define SAVE_MAX  0x300u
static void mode_save(uint32_t off, const uint32_t *w, uint32_t n) {   /* words to the scratchpad at SAVE_PAD + off */
    volatile uint32_t *p = (volatile uint32_t *)(SAVE_PAD + off);
    for (uint32_t i = 0; i < n && off + 4 * i < SAVE_MAX; i++) p[i] = w[i];
}

/* ---- CD NO-ACCESS (R1): no CD command, no index write; 1F801800h and I_STAT's CD bit logged as they change for 5 s ----
 * The drive free-running from power-on, seen from the host with nothing said to it: the reference for the emulator's drive
 * program booting on its own (fable-cd's ask). Out: pairs (Timer 2 count since the start, status | I_STAT bit 2 << 8). */
#define CDEV_MAX 48
static uint32_t cd_passive(uint32_t *ev, clk_t *c) {
    uint32_t n = 0, last = 0xFFFFFFFFu;
    const uint32_t t0 = clk(c);
    for (;;) {
        const uint32_t t = clk(c) - t0;
        if (t > 169344000u) break;                      /* 5 s */
        const uint32_t v = R8(CD_IDX) | (((R32(0x1F801070u) >> 2) & 1) << 8);
        if (v != last && n < CDEV_MAX) { ev[2 * n] = t; ev[2 * n + 1] = v; n++; last = v; }
    }
    return n;
}

/* ---- CD SPIN-UP (L2): Init, Setloc 00:02:16, SeekL, ReadN, Pause, each interrupt timed from the Init ----
 * Cold (WARM 0: the disc stopped, the drive just powered) against warm (WARM 1, a RESET with the disc spinning; 2, the soft
 * reset): the motor law from rest, the focus search's time, per unit (fable-cd's ask). Out: (time, cmd << 24 | IF << 16 |
 * response count << 8 | first response byte) per event, IF FFh for a command sent. No disc: the answers are INT5s, timed the same. */
#define CDS_MAX 48
static void cd_ack_all(void) { R8(CD_IDX) = 1; R8(0x1F801803u) = 0x1F; R8(CD_IDX) = 0; R32(0x1F801070u) = ~0x4u; }
static void cd_cmd(uint32_t cmd, const uint8_t *par, uint32_t np, uint32_t stopInt, uint32_t limit, uint32_t *ev, uint32_t *n, clk_t *c, uint32_t t0) {
    for (uint32_t w = 0; (R8(CD_IDX) & 0x80) && w < 20000; w++) {}
    R8(CD_IDX) = 0;
    for (uint32_t i = 0; i < np; i++) R8(0x1F801802u) = par[i];
    R8(0x1F801801u) = (uint8_t)cmd;
    const uint32_t ts = clk(c) - t0;
    if (*n < CDS_MAX) { ev[2 * *n] = ts; ev[2 * *n + 1] = (cmd << 24) | 0x00FF0000u; (*n)++; }
    for (;;) {
        const uint32_t t = clk(c) - t0;
        if (t - ts > limit) break;
        R8(CD_IDX) = 1; const uint32_t ifl = R8(0x1F801803u) & 0x1F; R8(CD_IDX) = 0;
        if (!ifl) continue;
        uint32_t k = 0, b0 = 0;
        while ((R8(CD_IDX) & 0x20) && k < 16) { const uint32_t b = R8(0x1F801801u); if (!k) b0 = b; k++; }
        if (*n < CDS_MAX) { ev[2 * *n] = t; ev[2 * *n + 1] = (cmd << 24) | (ifl << 16) | (k << 8) | b0; (*n)++; }
        cd_ack_all();
        if ((ifl & 7) == stopInt || (ifl & 7) == 5) break;
    }
}
static uint32_t cd_spinup(uint32_t *ev, clk_t *c) {
    uint32_t n = 0;
    const uint32_t t0 = clk(c);
    static const uint8_t LOC[3] = { 0x00, 0x02, 0x16 };
    cd_cmd(0x0A, 0, 0, 2, 33868800u * 12, ev, &n, c, t0);   /* Init: INT3, then INT2 when it has settled */
    cd_cmd(0x02, LOC, 3, 3, 33868800u, ev, &n, c, t0);      /* Setloc */
    cd_cmd(0x16, 0, 0, 2, 33868800u * 6, ev, &n, c, t0);    /* SeekL: INT3, INT2 at the target */
    cd_cmd(0x06, 0, 0, 1, 33868800u * 6, ev, &n, c, t0);    /* ReadN: INT3, INT1 at the first sector */
    cd_cmd(0x09, 0, 0, 2, 33868800u * 4, ev, &n, c, t0);    /* Pause: INT3, INT2 */
    return n;
}

/* ---- LINE SIGNATURE (SQUARE): RTS toggled 6 times, DTR 10, then 55h x 64 at 115,200 (the rack's idea: the bridge's line watch maps
 * the wires and checks the baud with no Unirom) ----
 * NOT AN ARMING PATTERN. pico-serial/pioport.c arms a port only on a level pattern steady for 200 ms (and then stays armed until
 * power-off), and its arming reads TX / RX and the RTS-out / DTR-out levels the Pico drives, with RTS-in / DTR-in low: here each
 * state of RTS and DTR lasts 25 ms, the lines end where they rested (both off, as Pre-Boot leaves them), and the bridge is already
 * armed from the Unirom-less boots before: nothing here can hold a pattern for 200 ms. SIO1_CTRL bit 5 is RTS (output), bit 1 DTR. */
static void line_wait(clk_t *c, uint32_t counts) { const uint32_t t0 = clk(c); while (clk(c) - t0 < counts) {} }
static void line_signature(link_t *l, clk_t *c) {
    const uint32_t base = 0x0001u;
    for (int i = 0; i < 6; i++) { R16(SIO1_CTRL) = base | 0x20u; line_wait(c, 847200); R16(SIO1_CTRL) = base; line_wait(c, 847200); }
    for (int i = 0; i < 10; i++) { R16(SIO1_CTRL) = base | 0x02u; line_wait(c, 847200); R16(SIO1_CTRL) = base; line_wait(c, 847200); }
    for (int i = 0; i < 64; i++) tx(l, 0x55);
    tx_drain(l);
}

/* ---- LINK BURST (UP): 4 KB of a known pattern and its CRC at 115,200, then (the PC answering) at the runner's high rate ----
 * "AELINK01", the rate's BAUD reload, the length, the seed, the pattern (tools/sio1speed.js's lcg: s = s * 1664525 + 1013904223,
 * byte = s >> 24), the CRC-32 (poly EDB88320h) of the 4,096 bytes, "\nENDLINK\n". Then "AELINKHI?\n": the PC moves the bridge to
 * 2,116,800 baud (reload 1) and sends 5Ah every 20 ms; the first one heard (3 s at most) starts the second burst at that rate,
 * and the rate goes back to 115,200 after it. No answer: the high burst is skipped. Per-boot link health before any job trusts
 * the link (tooling's ask). From the cart a byte takes ~1,000 cycles of loop, so the high rate is not saturated (6 bits of 10 idle
 * ~ what the cart's 8-bit bus allows): the burst shows what the line carries at that rate, not the line's top speed. */
static uint32_t crc32_step(uint32_t crc, uint32_t b) {
    crc ^= b & 0xFF;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    return crc;
}
static void link_burst(link_t *l, uint32_t reload, uint32_t seed) {
    txs(l, "AELINK01");
    tx32(l, reload); tx32(l, 4096); tx32(l, seed);
    uint32_t s = seed, crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < 4096; i++) { s = s * 1664525u + 1013904223u; const uint32_t b = s >> 24; tx(l, b); crc = crc32_step(crc, b); }
    tx32(l, ~crc);
    txs(l, "\nENDLINK\n");
    tx_drain(l);
}
static void link_modes(link_t *l, clk_t *c) {
    link_burst(l, 18, 0x4145u);
    txs(l, "AELINKHI?\n"); tx_drain(l);
    uint32_t got = 0;
    R16(SIO1_CTRL) = 0x0005;                             /* the receiver on for the PC's 5Ah (Pre-Boot has the transmitter alone) */
    R16(SIO1_BAUD) = 1;                                  /* the runner's high rate: 33,868,800 / (16 x 1) = 2,116,800 baud */
    const uint32_t t0 = clk(c);
    while (clk(c) - t0 < 101606400u) {                   /* 3 s */
        if (R16(SIO1_STAT) & 2) { if (R8(SIO1_DATA) == 0x5A) { got = 1; break; } }
    }
    if (got) link_burst(l, 1, 0x4146u);
    R16(SIO1_BAUD) = 18; R16(SIO1_CTRL) = 0x0001;
    if (got) { line_wait(c, 33868800); txs(l, "AELINKEND\n"); tx_drain(l); }   /* a second for the PC to put the bridge back */
}
