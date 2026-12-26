/*
 * cartrom/modes2.inc - cart ROM v4, the modes that need the Pre-Boot helpers in rom.c (gpu_info, frame_open_m, rec_*), included after
 * modes.inc by rom.c. 2026-11-17.
 */

/* ---- WARM-RESET TEST (CROSS): which state a RESET keeps (busvalue 2, GPU 2, the SPU's: "a warm-reset mode sets known odd values,
 * leaves a marker, asks for RESET; the next Pre-Boot says which kept them") ----
 * At the shell's entry (kernel up, nothing of ours running) it writes patterns into the chips the kernel does not write before
 * Pre-Boot: the timer targets, DMA 0, 1, 3, 4's MADR and BCR, the pad's baud, the SPU's voices 0-3 and IRQ address, the GPU's
 * drawing state (GP0 E2h-E6h, read back through GP1(10h)), the GTE's registers, a scratchpad block, two RAM blocks and 64 halfwords
 * of VRAM; then it reads each back (stage 16h, so a register that does not hold what was written - a read-only bit, a width -
 * shows) and marks RAM 4Ch AE5Ch:count, which power_marker reads as WARM 3. It then waits (20 minutes at most, "AEWARM\n" a
 * minute) for RESET. The next Pre-Boot - the BIOS has not yet touched these - reads the same list live (stage 17h).
 * tools/cartwarm.js pairs the two frames: planted, after RESET, and the power-on frame's value. */
#define WARM_REGS 41
static uint32_t warm_reg(uint32_t i, uint32_t *width, uint32_t *val) {   /* the i-th register's address; its width and pattern */
    *width = 2;
    if (i < 3) { *val = i == 0 ? 0x5A5Au : i == 1 ? 0xA5A5u : 0x3C3Cu; return 0x1F801108u + 0x10 * i; }
    if (i < 11) {
        const uint32_t ch = (i - 3) >> 1, ch4 = ch == 0 ? 0 : ch == 1 ? 1 : ch == 2 ? 3 : 4;
        *width = 4;
        *val = (i & 1) ? 0xA55A5AA5u ^ (ch << 24) : 0x005AA5A0u + (ch << 8);
        return 0x1F801080u + 0x10 * ch4 + 4 * (i & 1);                    /* MADR, BCR */
    }
    if (i == 11) { *val = 0x5AA5u; return 0x1F80104Eu; }                 /* JOY_BAUD */
    if (i == 12) { *val = 0x5AA5u; return 0x1F801DA4u; }                 /* SPU IRQ address */
    const uint32_t v = (i - 13) / 7, k = (i - 13) % 7;
    *val = 0xA500u + v * 16 + k;                                          /* vol L, R, pitch, start, ADSR lo, hi, (not the live envelope), repeat */
    return 0x1F801C00u + v * 16 + (k == 6 ? 14 : 2 * k);
}
static void warm_gpu_plant(void) {
    R32(GP0) = 0xE20ABCDEu; R32(GP0) = 0xE3000000u | (0x123u << 10) | 0xA5u; R32(GP0) = 0xE4000000u | (0x155u << 10) | 0x2AAu;
    R32(GP0) = 0xE5000000u | (0x2AAu << 11) | 0x155u; R32(GP0) = 0xE6000003u;
}
static uint32_t wvram_start(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    for (uint32_t n = 0; !(R32(GPUSTAT) & (1u << 26)); n++) if (n > 20000) return 0;
    R32(GP0) = 0xC0000000u; R32(GP0) = (y << 16) | x; R32(GP0) = (h << 16) | w;
    for (uint32_t n = 0; !(R32(GPUSTAT) & (1u << 27)); n++) if (n > 20000) return 0;
    return 1;
}
extern void gte_write(const uint32_t *v);
static void warm_frame(link_t *l, uint32_t stage, uint32_t mw) {          /* the live values, in the list's order */
    frame_open_m(l, stage, mw);
    uint32_t v[WARM_REGS];
    for (uint32_t i = 0; i < WARM_REGS; i++) { uint32_t w, p; const uint32_t a = warm_reg(i, &w, &p); v[i] = w == 4 ? R32(a) : R16(a); }
    rec_words(l, 0x5A, 0, v, WARM_REGS);
    { uint32_t g[7]; gpu_info(g); rec_words(l, 0x0C, 0, g, 7); }
    { uint32_t g[64]; gte_read(g); rec_words(l, 0x07, 0, g, 64); }
    rec_words(l, 0x5C, 0x1F800200u, (const uint32_t *)0x1F800200u, 32);
    rec_words(l, 0x5C, 0x801FE000u, (const uint32_t *)0xA01FE000u, 64);
    rec_words(l, 0x5C, 0x800E0000u, (const uint32_t *)0xA00E0000u, 64);
    { uint32_t w[32]; const uint32_t ok = wvram_start(0, 500, 64, 1); for (int k = 0; k < 32; k++) w[k] = ok ? R32(GPUREAD) : 0;
      rec_words(l, 0x5D, 500, w, 32); }
    frame_close(l);
}
static void warm_plant(link_t *l, clk_t *c, uint32_t mw, uint32_t count) {
    for (uint32_t i = 0; i < WARM_REGS; i++) { uint32_t w, p; const uint32_t a = warm_reg(i, &w, &p); if (w == 4) R32(a) = p; else R16(a) = (uint16_t)p; }
    warm_gpu_plant();
    { uint32_t g[64]; for (uint32_t i = 0; i < 64; i++) g[i] = 0xA5000000u | (i << 8) | 0x5Au; gte_write(g); }
    for (uint32_t i = 0; i < 32; i++) R32(0x1F800200u + 4 * i) = 0x3C3C0000u | i;
    for (uint32_t i = 0; i < 64; i++) { R32(0xA01FE000u + 4 * i) = 0xA5A50000u | i; R32(0xA00E0000u + 4 * i) = 0x5A5A0000u | i; }
    for (uint32_t n = 0; !(R32(GPUSTAT) & (1u << 26)); n++) if (n > 20000) break;
    R32(GP0) = 0xA0000000u; R32(GP0) = (500u << 16) | 0u; R32(GP0) = (1u << 16) | 64u;
    for (uint32_t i = 0; i < 32; i++) R32(GP0) = 0x5A000000u | (i << 16) | 0xA500u | i;
    warm_frame(l, 0x16, mw);
    R32(0x8000004Cu) = (0xAE5Cu << 16) | (count & 0xFFFF);
    txs(l, "AEWARM\n"); tx_drain(l);
    const uint32_t t0 = clk(c);
    uint32_t next = 33868800u * 60;
    while (clk(c) - t0 < 33868800u * 1200) {            /* 20 minutes, then the runner as any boot */
        if (clk(c) - t0 > next) { txs(l, "AEWARM\n"); tx_drain(l); next += 33868800u * 60; }
    }
}

/* ---- PROBE SLOT (TRIANGLE: RAM, CIRCLE: the cart): a small program run uncached at Pre-Boot, before the BIOS has touched anything ----
 * The image: "AEPROBE1" (8), the image's length (4), its output area's size in bytes (4, 2,048 at most), then the code at +16, run
 * as `uint32_t probe(uint8_t *out, uint32_t outsize)` (the cart's own stack; no kernel exists yet: nothing but the hardware) at
 * A0100010h, the output area after the image. RAM mode: the image is at 80100000h as the last boot left it (RAM survives a RESET
 * and the soft reset up to Pre-Boot, the way 4Ch does: tools/cartmode.js sends it through the runner and soft-resets). Cart mode:
 * the image the cart carries (payload PROB: tools/cartbuild.js --probe=<file> puts yours there; the default reads the timers, PRID
 * and the bus latch) is copied to 80100000h and run. Out: stage 15h, words {length, output size, return value, Timer 2 counts it
 * took, the source (0 RAM, 1 cart, FFh none)} and the output bytes; the first 256 are kept for the break. */
static int probe_run(link_t *l, uint32_t fromCart, clk_t *c, uint32_t mw) {
    volatile uint32_t *img = (volatile uint32_t *)0xA0100000u;
    uint32_t src = fromCart;
    if (fromCart) {
        uint32_t a, sz;
        if (!pl_find(PL_ID('P', 'R', 'O', 'B'), &a, &sz) || sz > 0x4000) src = 0xFF;
        else for (uint32_t i = 0; i < sz; i += 4) img[i >> 2] = rd32((const volatile uint8_t *)(a + i));
    }
    const uint32_t len = img[2], cap = img[3];
    if (src == 0xFF || img[0] != PL_ID('A', 'E', 'P', 'R') || img[1] != PL_ID('O', 'B', 'E', '1') || len < 16 || len > 0x40000 || cap > 2048) src = 0xFF;
    uint32_t res[5] = { len, cap, 0, 0, src };
    volatile uint8_t *out = (volatile uint8_t *)(0xA0100000u + ((len + 15) & ~15u));
    if (src != 0xFF) {
        for (uint32_t i = 0; i < cap; i++) out[i] = 0;
        const uint32_t t0 = clk(c);
        res[2] = ((uint32_t (*)(volatile uint8_t *, uint32_t))0xA0100010u)((volatile uint8_t *)out, cap);
        res[3] = clk(c) - t0;
    } else res[0] = res[1] = 0;
    frame_open_m(l, 0x15, mw);
    rec_words(l, 0x58, 0, res, 5);
    if (src != 0xFF) rec_bytes(l, 0x59, (uint32_t)out, out, cap);
    frame_close(l);
    if (src != 0xFF) { mode_save(0, res, 5); mode_save(0x14, (const uint32_t *)out, cap > 0x100 ? 0x40 : cap >> 2); }
    return src != 0xFF;
}

#define DRAWS_RAM   (COLD_RAM + 0x100u)
#define BOOTLOG_RAM (COLD_RAM + 0x500u)

/* ---- EXP-WINDOW (DOWN, GameShark only): busvalue's hwtests/exp-window as a cart-run option (wanted here) ----
 * BUILT, NEVER RUN ON A CONSOLE: its loads past an expansion region's size field may raise a bus error the test's own vector
 * handles - or freeze the console (the fuzzer's hang90000 did, on a load nothing acknowledged). So only a pad chooses it (pre_main),
 * and a console that freezes needs RESET. Run under the harness like any payload (EXPW), the kernel's RAM kept and put back (the
 * test writes the exception vector at 80h), its text kept at A0140000h (64 KB) and sent whole as stage 19h, 4,096-byte records;
 * the first 4 KB also at BOOTLOG_RAM for the runner's 'M'. PREDICTED.txt is the
 * test's own expectation. */
static void expwin_run(link_t *l, uint32_t mw) {
    uint32_t a, sz;
    if (!pl_find(PL_ID('E', 'X', 'P', 'W'), &a, &sz)) return;
    const int r = pl_run(a, 0xA0140000u, 0x10000u, PL_KERNEL, 0);
    uint32_t n = PLS->n; if (n > 0x10000) n = 0x10000;
    volatile uint8_t *s = (volatile uint8_t *)0xA0140000u, *t = (volatile uint8_t *)BOOTLOG_RAM;
    for (uint32_t i = 0; i < n && i < 0x1000; i++) t[i] = s[i];
    uint32_t h[3] = { (uint32_t)r, n, 0 };
    frame_open_m(l, 0x19, mw);
    rec_words(l, 0x5E, 0, h, 3);
    for (uint32_t o = 0; o < n; o += 0x1000) rec_bytes(l, 0x56, 0x80140000u + o, s + o, n - o > 0x1000 ? 0x1000 : n - o);
    frame_close(l);
}

/* ---- the draws (the break, before the runner): what this boot drew, kept in the cold block's RAM copy ----
 * Two programs from the cart, run in RAM under the runner's hooks (pl_run) before the runner is copied in, so the runner and its
 * build stay as they were: DRAW (hwtests/cart-draws, the runner's own instruments: the refresh phase, the SPU's sample phase, phi -
 * the video's place within a CPU cycle - at the first VBlank landing, V = 24,000 as `--video` lands) writes its words at
 * A0190100h (1,024 bytes: 12 words, the 256-byte refresh table, the vernier's 120 reads and offsets); BOOT (hwtests/spu-bootprobe, the SPU session's: the key-on class
 * and the envelope phase this boot drew) prints its rows, kept at A0190500h (4 KB; its length in the last word of the draws area).
 * tools/spuboot.js reads that text against the emulator. cart-draws saves and restores the timers' modes and targets. */
static void run_draws(link_t *l, uint32_t mw) {
    uint32_t a, sz;
    volatile uint32_t *d = (volatile uint32_t *)DRAWS_RAM;
    for (uint32_t i = 0; i < 256; i++) d[i] = 0;
    if (pl_find(PL_ID('B', 'O', 'O', 'T'), &a, &sz)) {
        pl_run(a, 0xA0140000u, 0x10000u, PL_KERNEL, 0);
        uint32_t n = PLS->n; if (n > 0x1000) n = 0x1000;
        volatile uint8_t *s = (volatile uint8_t *)0xA0140000u, *t = (volatile uint8_t *)BOOTLOG_RAM;
        for (uint32_t i = 0; i < n; i++) t[i] = s[i];
        d[255] = n;
    }
    /* cart-draws second: spu-bootprobe (above) keeps the boot's key-on class and envelope phase only if nothing else has touched the SPU
     * before it (tools/spuboot.js says so), and cart-draws' own SPU probe writes the transfer control and, if the SPU is off, SPUCNT */
    if (pl_find(PL_ID('D', 'R', 'A', 'W'), &a, &sz)) pl_run(a, 0xA0140000u, 0x10000u, PL_KERNEL, 0);
    if (pl_find(PL_ID('P', 'R', 'O', 'B'), &a, &sz)) {   /* the layout record (tools/cartlayout.js: where the timed routines sit) follows the probe image, 16-aligned after its length word */
        const uint32_t off = (rd32((const volatile uint8_t *)(a + 8)) + 15) & ~15u;
        if (off < sz && sz - off <= 300) for (uint32_t i = off; i < sz; i += 4) d[180 + ((i - off) >> 2)] = rd32((const volatile uint8_t *)(a + i));
    }
    const uint32_t n = d[255];
    frame_open_m(l, 0x18, mw);
    rec_words(l, 0x57, DRAWS_RAM, (const uint32_t *)DRAWS_RAM, 255);
    rec_bytes(l, 0x56, BOOTLOG_RAM, (const volatile uint8_t *)BOOTLOG_RAM, n);
    frame_close(l);
}

/* ---- PRE-KERNEL 902 (R2, GameShark only): the console fuzzer's control batch, run at Pre-Boot with no kernel (its own
 * spec) ----
 * batch-902.exe unchanged: its image (C000h of text at 80010000h) is copied from the cart, two syscall words patched out (80013010h and
 * 80013020h: interrupts are already off before the kernel), RAM A0h given a stub that jumps to crt.s k902_a0, and the exe called at
 * 80013114h. The handler does A(44h) FlushCache as our own isolate-and-clear and catches A(3Fh) printf: each result line ("c id tCold
 * tWarm ..." - k902_printf) is kept as 16 bytes + 8 a case in RAM at 8017E000h (magic 'F902', the count, the last id; tCold and tWarm
 * 16 bits; the nine hashes folded FNV-1a style), and "\nDone.\n" - main() never returns - ends the run. The 520 bytes go out as stage
 * 14h (tag 5Fh) and into the scratchpad's low words for the break (copied to RAM at COLD_RAM + 1500h). Timings before the kernel differ
 * from the BIOS-booted 902 rows (the delay registers are whatever the BIOS had set by Pre-Boot): that is what the run measures. */
#define K902_RES 0xA017E000u
void k902_printf(const char *fmt, uint32_t a1, uint32_t a2, uint32_t a3, const uint32_t *csp) {
    volatile uint8_t *r = (volatile uint8_t *)K902_RES;
    volatile uint32_t *w = (volatile uint32_t *)K902_RES;
    if (fmt[0] == 'c' && fmt[1] == ' ') {                     /* a result line: c id tCold tWarm, the nine hashes at the caller's sp + 16.. */
        const uint32_t k = w[1];
        if (k < 63 + 8) {
            uint32_t h = 0x811C9DC5u;
            for (int i = 0; i < 9; i++) { h ^= csp[4 + i]; h *= 0x01000193u; }
            volatile uint8_t *e = r + 16 + 8 * k;
            e[0] = (uint8_t)a2; e[1] = (uint8_t)(a2 >> 8); e[2] = (uint8_t)a3; e[3] = (uint8_t)(a3 >> 8);
            e[4] = (uint8_t)h; e[5] = (uint8_t)(h >> 8); e[6] = (uint8_t)(h >> 16); e[7] = (uint8_t)(h >> 24);
        }
        w[1] = k + 1; w[2] = a1;
    } else if (fmt[0] == '\n' && fmt[1] == 'D' && fmt[2] == 'o' && fmt[3] == 'n' && fmt[4] == 'e') {
        MTC0(12, MFC0(12) & ~1u);
        pl_longjmp(PLS->jb, 1);
    }
}
extern void k902_a0(void);
static void k902_prep(void) {
    volatile uint32_t *t = (volatile uint32_t *)0xA0013000u;
    t[(0x13010 - 0x13000) >> 2] = 0;                          /* the syscall words: EnterCriticalSection, ExitCriticalSection */
    t[(0x13020 - 0x13000) >> 2] = 0;
    volatile uint32_t *a0 = (volatile uint32_t *)0xA00000A0u;  /* the kernel's A0 vector: lui t2, hi; ori t2, t2, lo; jr t2; nop */
    const uint32_t h = (uint32_t)k902_a0;
    a0[0] = 0x3C0A0000u | (h >> 16); a0[1] = 0x354A0000u | (h & 0xFFFF); a0[2] = 0x01400008u; a0[3] = 0;
}
static int k902_run(link_t *l, uint32_t mw) {
    uint32_t a, sz;
    if (!pl_find(PL_ID('K', '9', '0', '2'), &a, &sz)) return 0;
    volatile uint32_t *w = (volatile uint32_t *)K902_RES;
    for (uint32_t i = 0; i < 130; i++) w[i] = 0;
    w[0] = 0x32303946u;
    const int r = pl_run(a, 0xA0140000u, 0x1000u, 0, k902_prep);
    uint32_t h[2] = { (uint32_t)r, w[1] };
    frame_open_m(l, 0x14, mw);
    rec_words(l, 0x5E, 1, h, 2);
    rec_bytes(l, 0x5F, K902_RES, (const volatile uint8_t *)K902_RES, 520);
    frame_close(l);
    mode_save(0, (const uint32_t *)K902_RES, 130);
    return r;
}

/* ---- CART START (L1) and its COLD twin (R3): the test the cart carries, started by the cart (hwtests/cart-start) ----
 * brk_main calls start_run at the shell's break with no SIO1 traffic before it. CART START runs hwtests/cart-start, the runner's own
 * locked start with its arguments from here (the program says what they are): it copies the test (TST0-TST3: the d-pad held, or the mode
 * word, picks it), restores the machine as the runner would, locks the video, the refresh and calls it. The params it reads are at
 * 80190F00h (below). COLD (STARTCOLD) is the other: the test copied and called with nothing locked and the I-cache as found, under the
 * runner's putchar hooks, for the tests that read what power-on and the BIOS left (the I-cache tags, the scratchpad, the GTE): its
 * start cycle is not reproducible, so its rows must not be times. Both leave the printout at 80140000h and the words at 80190F80h. */
/* TEST 4: A PROGRAM THE RUNNER LEFT IN RAM (v5; the console fuzzer's ask, whose batches differ every run and cannot be flashed). tools/cartmode.js --ramexe wraps a PS-X EXE in a
 * carrier the runner loads at 80100000h: a stub (the mode word, the soft reset), at 80100100h the record 'AERAMST1', the exe's length and its FNV-1a (32 bits), and at 80100800h the
 * exe itself. The soft reset keeps RAM; this emulator (the real BIOS code) leaves 98000h-12FFFFh as it found it up to the break and past it. Here the record and the sum are
 * checked - a clobbered image is never run - and the program is run by hwtests/cart-start from where it lies (it copies the header and the text from the address it is given). The
 * CARTSTART line's exe= is then the image's FNV-1a. On a failure the params at 80190F00h read 'CSPB' (not 'CSP1'): word 1 the length, 2 the sum computed, 3 the sum stored, 4 why
 * (1 no record, 2 a length out of range, 3 the sum differs) - tools/cartread.js shows it. The largest image is 2F000h bytes: the runner keeps the kernel's RAM at 80130000h. */
static uint32_t ram_start_find(volatile uint32_t *p, uint32_t *ta, uint32_t *ts, uint32_t *sum) {
    const volatile uint32_t *r = (const volatile uint32_t *)0xA0100100u;
    p[0] = 0x42505343u; p[1] = r[2]; p[3] = r[3];   /* 'CSPB' until it is known good */
    if (r[0] != PL_ID('A', 'E', 'R', 'A') || r[1] != PL_ID('M', 'S', 'T', '1')) { p[4] = 1; return 1; }
    const uint32_t len = r[2];
    if (len < 0x900 || len > 0x2F000u) { p[4] = 2; return 2; }
    const volatile uint8_t *b = (const volatile uint8_t *)0xA0100800u;
    uint32_t h = 0x811C9DC5u;
    for (uint32_t i = 0; i < len; i++) { h ^= b[i]; h *= 0x01000193u; }
    p[2] = h;
    if (h != r[3]) { p[4] = 3; return 3; }
    p[4] = 0; *ta = 0x80100800u; *ts = len; *sum = h;
    return 0;
}
#if EXTRAS
static void start_result_db(uint32_t mw);
#endif
static void start_run(link_t *x, const uint32_t *regs, uint32_t mw, int cold) {
    const uint32_t idx = (mw >> 16) & 15;
    uint32_t ta = 0, ts = 0, ca, cs, sha = 0;
    volatile uint32_t *p = (volatile uint32_t *)0xA0190F00u;
    for (uint32_t i = 0; i < 64; i++) p[i] = 0;
    if (idx == 4) { if (ram_start_find(p, &ta, &ts, &sha)) return; }
    else {
        const uint32_t id = PL_ID('T', 'S', 'T', '0' + (idx & 3));
        if (!pl_find(id, &ta, &ts) && !pl_find(PL_ID('T', 'S', 'T', '0'), &ta, &ts)) return;
        sha = pl_sha4(id);
    }
    p[0] = 0x31505343u; p[1] = ta; p[2] = ts; p[3] = idx == 4 ? 2 : 0;   /* word 3: bit 0 the SPU lock (the program asks), bit 1 the program came from RAM */
    p[4] = MFC0(12); p[5] = R32(0x1F801074u); p[6] = R32(0x1F801070u); p[7] = regs[30];
    p[8] = R32(0xA000004Cu) & 0xFFFF; p[9] = (mw >> 24) & 3; p[10] = sha;
    if (cold) {
        pl_run(ta, 0xA0140000u, 0x10000u, PL_KERNEL | PL_NOFLUSH, 0);
        const uint32_t n = PLS->n > 0x10000 ? 0x10000 : PLS->n;
        volatile uint32_t *q = (volatile uint32_t *)0xA0190F80u;
        q[0] = 0x31525343u; q[1] = PLS->n; q[10] = 1;
        frame_open_m(x, 0x1B, mw);
        rec_words(x, 0x5E, 2, (const uint32_t *)p, 11);
        for (uint32_t o = 0; o < n; o += 0x1000) rec_bytes(x, 0x56, 0x80140000u + o, (const volatile uint8_t *)(0xA0140000u + o), n - o > 0x1000 ? 0x1000 : n - o);
        frame_close(x);
        return;
    }
    if (!pl_find(PL_ID('C', 'S', 'T', 'R'), &ca, &cs)) return;
    pl_run(ca, 0xA0140000u, 0x10000u, 0, 0);
#if EXTRAS
    start_result_db(mw);   /* (v5) the printout and the results out the DB-25 too, whatever the test did to SIO1 */
#endif
}

/* ---- HANG REPORTS, the DB-25's way (v5; the console fuzzer's list, 2026-11-17) - in BOTH builds since the next image: the Power Replay sends it in a minimal stage 11h frame over SIO1 (rom.c) ----
 * Record 2Dh, 79 words (88 since the next image, below): 0-1 the fuzz host's breadcrumb (RAM 8012FC00h, 8 bytes: word 0 the case id, word 1 the phase - 1 timed, 2 read-back, 0 between cases), 2 EPC (live hits
 * only), 3-10 the eight instruction words EPC-16 .. EPC+12 (zeros when EPC is not in RAM or the BIOS), 11-13 Timer 0-2's MODE as found (a read clears the reached bits: a live hit only),
 * 14-77 the first 64 words at 80100000h (the case's code buffer), 78 the host's STEP word at 8012FC08h (C0h | id at a case's start, 82h-88h through setup, the runs, the read-back and the c line, 93h / 9Fh
 * around the loop: the fuzzer's fe2cff487 - LAST so no index the autopsy already reads moves), 79-87 (the next image) THE RUNNER'S OWN words at 8012FC10h (RK, hwtests/runner/main.cpp "THE RESTORE'S GUARDS AND ITS STEP WORD"):
 * 79 its step word (524Bxxxxh: 0100h a command awaited, 0102h-0105h a run's stages, 10h-FFh the restore's own steps), 80 the flags (bit per wait that reached its bound, bit 31 the restore ran to its end), 81 the restores run, 82 GPUSTAT, 83 DPCR, 84 CHCR2,
 * 85 CHCR4 and 86 SPUCNT | SPUSTAT << 16 as the last restore found them (what the program before left), 87 the sound RAM block its zeroing reached - what a hang in the runner's own start leaves, where the fuzz host's words say nothing.
 * A hook frame carries it live; the Pre-Boot extras frame carries the breadcrumb and the 64 words of a boot that
 * followed a RESET (RAM survives it; the CPU's registers and the controllers do not - so what is asked of a wedge is what is left in RAM). DMA, interrupts, GPU, MDEC, SPU, the
 * timers' counts, the delay registers and the CD's status byte are already in a hook frame (RECS_HOOK). A CPU that hangs with nothing to break on cannot be made to send any
 * of it: README "The external clock, hang reports ...". */
static void hang_rec(link_t *l, uint32_t epc, int live) {
    uint32_t w[88];
    for (uint32_t i = 0; i < 88; i++) w[i] = 0;
    const volatile uint32_t *bc = (const volatile uint32_t *)0xA012FC00u;
    w[0] = bc[0]; w[1] = bc[1]; w[78] = bc[2];
    const volatile uint32_t *rkw = (const volatile uint32_t *)0xA012FC10u;
    for (uint32_t i = 0; i < 9; i++) w[79 + i] = rkw[i];
    if (live) {
        w[2] = epc;
        const uint32_t p = epc & 0x1FFFFFFFu;
        if (!(epc & 3) && ((p >= 16 && p < 0x001FFFE0u) || (p >= 0x1FC00010u && p < 0x1FC7FFE0u)))
            for (uint32_t i = 0; i < 8; i++) w[3 + i] = R32((p - 16 + 4 * i) | 0xA0000000u);
        w[11] = R16(0x1F801104u); w[12] = R16(0x1F801114u); w[13] = R16(0x1F801124u);
    }
    for (uint32_t i = 0; i < 64; i++) w[14 + i] = R32(0xA0100000u + 4 * i);
    rec_words(l, 0x2D, 0, w, 88);
}
#if EXTRAS
/* ---- UPLOAD OVER THE DB-25 (v5; main's ask: the link moves ~330 KB/s against SIO1's 11): CART START test 4's program from the PC ----
 * Asked for at Pre-Boot (the boot command B2h, tools/dbsend.js), received here at the break: 8 bytes - the exe's length (LE) and its FNV-1a (LE) - then the exe in requests of up to 32,768,
 * to 80100800h (32 KB a request, the rest of each from RAM at the bus's pace: db_get_fast), with the AERAMST1 record (the PC's sum) at 80100100h; start_run's ram_start_find recomputes the sum over what lies in RAM and refuses a mismatch - the same check as the
 * runner path's (tools/cartmode.js --ramexe). Nothing here touches SIO1. No answer, a short image or a timeout: no record is written, and start_run's ram_start_find then reports 'CSPB', why 1 (no record). */
static const uint32_t DBFAST[] = {   /* tools/dbfastasm.js */
    0x3c081f02u, 0x3c091f06u, 0x00001021u, 0x10450015u, 0x00000000u, 0x3c0b0010u, 0x910a0010u, 0x00000000u, 0x314a0001u, 0x15400006u, 0x00000000u, 
    0x256bffffu, 0x1560fff9u, 0x00000000u, 0x1000000au, 0x00000000u, 0x912c0000u, 0xa1200008u, 0xa08c0000u, 0x24840001u, 0x24420001u, 0x910a0010u, 
    0x910a0010u, 0x1000ffebu, 0x00000000u, 0x03e00008u, 0x00000000u
};
/* The receive loop in RAM: the cart's own code is uncached ROM (every instruction a bus fetch, ~12 us a byte through db_get); this is copied to 801A0000h and run from the I-cache, so a byte
 * costs its exchange's bus accesses. Same scratch as clock_train (never both at once). Returns how many of n arrived. */
static uint32_t db_get_fast(volatile uint8_t *dst, uint32_t n) {
    volatile uint32_t *r = (volatile uint32_t *)0xA01A0000u;
    for (uint32_t i = 0; i < sizeof DBFAST / 4; i++) r[i] = DBFAST[i];
    flush_icache();
    uint32_t (*f)(volatile uint8_t *, uint32_t) = (uint32_t (*)(volatile uint8_t *, uint32_t))0x801A0000u;
    return f(dst, n);
}
static void dbload_run(void) {
    volatile uint32_t *p = (volatile uint32_t *)0xA0190F00u;
    for (uint32_t i = 0; i < 64; i++) p[i] = 0;
    if (!comms_present()) return;
    uint8_t h[8];
    if (!db_req(8) || !db_get(h, 8, 4000000, 600000)) return;   /* the first byte may wait for the PC to be told (~5 s of reads) */
    const uint32_t len = h[0] | (h[1] << 8) | (h[2] << 16) | ((uint32_t)h[3] << 24), sum = h[4] | (h[5] << 8) | (h[6] << 16) | ((uint32_t)h[7] << 24);
    p[1] = len; p[3] = sum;
    if (len < 0x900 || len > 0x2F000u) { p[4] = 2; return; }
    volatile uint8_t *dst = (volatile uint8_t *)0xA0100800u;
    uint32_t got = 0;
    while (got < len) {
        uint32_t k = len - got; if (k > 32768) k = 32768;
        if (!db_req(k)) return;
        if (!db_get((uint8_t *)dst + got, 1, 4000000, 600000)) return;          /* the first byte of a request may wait for the PC (the host's USB) */
        if (k > 1 && db_get_fast(dst + got + 1, k - 1) != k - 1) return;      /* the rest at the bus's own pace */
        got += k;
    }
    volatile uint32_t *r = (volatile uint32_t *)0xA0100100u;
    r[0] = PL_ID('A', 'E', 'R', 'A'); r[1] = PL_ID('M', 'S', 'T', '1'); r[2] = len; r[3] = sum;
    p[4] = 0;                                              /* start_run reads the image and takes it from here (its own check gives 'CSPB' / 3 on a bad sum) */
}
/* THE RESULT OF A CART START, out the DB-25 alone (stage 1Eh): so a test that leaves SIO1 at a baud rate nobody listens at (or wedges it) still gets its printout out - the console
 * fuzzer's and the SIO1 tests' ask. Records: 5Eh the params, 2Fh the results block, 56h the log, 56h the vernier's raw reads. */
static void start_result_db(uint32_t mw) {
    if (!comms_present()) return;
    link_t d = { 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0 };
    const volatile uint32_t *q = (const volatile uint32_t *)0xA0190F80u;
    uint32_t n = q[1]; if (n > 0x10000) n = 0x10000;
    frame_open_m(&d, 0x1E, mw);
    rec_words(&d, 0x5E, 0, (const uint32_t *)0xA0190F00u, 16);
    rec_words(&d, 0x2F, 0, (const uint32_t *)0xA0190F80u, 20);
    for (uint32_t o = 0; o < n; o += 0x1000) rec_bytes(&d, 0x56, 0x80140000u + o, (const volatile uint8_t *)(0xA0140000u + o), n - o > 0x1000 ? 0x1000 : n - o);
    if (q[11]) rec_bytes(&d, 0x56, 0x80191800u, (const volatile uint8_t *)0xA0191800u, 360);
    frame_close(&d);
}
#endif
#if EXTRAS
/* ---- CLOCK (v5; SELECT + START, or the mode word 0Dh; the GameShark only): AN EXTERNAL CLOCK FOR THE CONSOLE'S OWN DURATIONS (wanted here, 2026-11-17).
 * The Pico on the DB-25 (pico-dbcap/main_ts.c) timestamps every ACK pulse - every byte written to 1F060008h - on its own crystal, ~13 ns, and the core turns a byte between frames
 * in 0A0h-0DFh into a line "MARK <tag> <ns>" (tools/dbmarks.js reads them). So the console can be timed from OUTSIDE: this mode writes marks around what it does and reports what its
 * own Timer 2 said, in a frame (stage 1Dh, record 2Ch), and the two are set side by side:
 *   A0h ... A1h  a spin of 33,868,800 Timer 2 counts (1 s of the CPU's clock): the Pico's seconds for that many CPU cycles = the console's clock against the Pico's crystal
 *   B0h, C0h-CFh a VBlank edge each (I_STAT bit 0), 61 edges: the frame period in the Pico's time, and the cycles Timer 2 counted for every one (the video clock against the CPU's)
 *   D0h-D3h     128 byte stores to 1F060008h in a row, run from RAM: every store is an ACK, so the Pico's ACK-to-ACK times are the bus write cycle as seen outside the console
 *               (D0: the first run, cold I-cache; D1: the second, warm; D2 / D3: the same with 8 nops between the stores)
 *   A2h          done.
 * The frame's words: 0 the spin asked, 1 the spin counted, 2 the frames (60), 3-63 Timer 2 at each VBlank edge from the first (61 values), 64-67 the cycles each train took (D0-D3),
 * 68 the stores a train has (128), 69 the nops between in D2 / D3 (8), 70 the Pico seen on the DB-25 (1: the marks went somewhere), 71 Timer 2's mode as found (put back). A console with
 * no Pico on the DB-25 still runs it (the stores go nowhere) and reports its side; the Pico's lines come from main_ts.c's firmware (main.c ignores marks as it ignores any byte
 * outside a frame: they pass through as bytes). Written to nothing but 1F060008h (the comms-out register, as the DB-25 pipe does) and a few words of RAM at 801A0000h. */
#define CLK_MARK(t) (R8(COMMS_OUT) = (uint8_t)(t))
static uint32_t clock_train(uint32_t tag, uint32_t gap, uint32_t n, clk_t *c) {
    volatile uint32_t *r = (volatile uint32_t *)0xA01A0000u;   /* written uncached, run cached: after flush_icache the first pass fills the I-cache lines, the second runs warm */
    uint32_t k = 0;
    r[k++] = 0x3C081F06u;                                       /* lui t0, 1F06h */
    r[k++] = 0x34090000u | (tag & 0xFFu);                       /* ori t1, zero, tag */
    for (uint32_t i = 0; i < n; i++) { r[k++] = 0xA1090008u; for (uint32_t g = 0; g < gap; g++) r[k++] = 0; }   /* sb t1, 8(t0); gap nops */
    r[k++] = 0x03E00008u; r[k++] = 0;                           /* jr ra; nop */
    flush_icache();
    void (*f)(void) = (void (*)(void))0x801A0000u;
    uint32_t t0 = clk(c);
    f();
    return clk(c) - t0;
}
static void clock_run(link_t *x, uint32_t mw) {
    uint32_t w[72];
    for (uint32_t i = 0; i < 72; i++) w[i] = 0;
    const uint32_t t2m = R16(0x1F801124u);
    R16(0x1F801124u) = 0;                                       /* Timer 2 at the system clock, free running: the cart's clk() counts CPU cycles */
    clk_t c; clk_start(&c);
    const int db = comms_present();
    w[70] = (uint32_t)db; w[71] = t2m;
    /* 1 s of CPU clock */
    w[0] = 33868800u;
    CLK_MARK(0xA0);
    const uint32_t s0 = clk(&c);
    while (clk(&c) - s0 < w[0]) {}
    w[1] = clk(&c) - s0;
    CLK_MARK(0xA1);
    /* 61 VBlank edges */
    w[2] = 60;
    R32(0x1F801070u) = ~1u;
    uint32_t e0 = 0;
    for (uint32_t k = 0; k <= 60; k++) {
        const uint32_t d0 = clk(&c);
        while (!(R32(0x1F801070u) & 1) && clk(&c) - d0 < 2000000u) {}
        const uint32_t t = clk(&c);
        CLK_MARK(k == 0 ? 0xB0 : 0xC0 + (k & 0x0F));
        if (k == 0) e0 = t;
        w[3 + k] = t - e0;
        R32(0x1F801070u) = ~1u;
    }
    /* the write trains: 128 stores, the first run cold and the second warm; then the same with 8 nops between */
    w[68] = 128; w[69] = 8;
    w[64] = clock_train(0xD0, 0, 128, &c);
    w[65] = clock_train(0xD1, 0, 128, &c);
    w[66] = clock_train(0xD2, 8, 128, &c);
    w[67] = clock_train(0xD3, 8, 128, &c);
    CLK_MARK(0xA2);
    R16(0x1F801124u) = (uint16_t)t2m;
    frame_open_m(x, 0x1D, mw);
    rec_words(x, 0x2C, 0, w, 72);
    frame_close(x);
}
#endif
