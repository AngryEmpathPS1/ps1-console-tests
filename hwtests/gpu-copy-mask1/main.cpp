/*
 * gpu/gpu-copy-mask1 - what GP0(E6h)'s two mask bits do to a VRAM-to-VRAM copy (GP0(80h)), beside a CPU-to-VRAM upload (A0h) and a
 * fill (02h), read back through GP0(C0h) (2026-12-18).
 *
 * WHY. Nothing here copies VRAM with E6h's bits on and reads bit 15 back: the tooling session's mutation run (experiments/mutants/
 * gpu-copy-setmask.txt) dropped the set-mask from the copy (`this.vram[d] = this.setMask ? (tmp[k] | 0x8000) : tmp[k]` -> `tmp[k]`)
 * and every GPU gate stayed green. psx-spx says the mask settings apply to the copy and the upload and not to the fill; it has been
 * wrong before (AngryEmpath, 2026-11), so this asks the console.
 *
 * WHAT IT DOES. A source 10 x 2 at (512,300): pixel i of a row (i*0421h + 1111h) & 7FFFh, with bit 15 set on every third (i % 3 == 0).
 * A destination background 10 x 2 at (601,302) - an ODD x, so the copy's pixels sit across the GPU's 16-pixel blocks unaligned:
 * pixel i 2200h + 11h*i, bit 15 set on every other (i odd). Both uploaded with E6h = 0. Then for each E6h value m = 0..3 (bit 0
 * set the mask bit, bit 1 check it):
 *   COPY m   the source copied onto the background with E6h = m (GP0(80h), 10 x 2)
 *   A0 m     the source's words uploaded onto the background with E6h = m (GP0(A0h), 10 x 2)
 *   FILL m   a fill of 14A5h (282828h), 16 x 2 at (608,310), over a background with bit 15 set on every other pixel, with E6h = m
 * and the destination read back with E6h = 0 through GP0(C0h): 12 x 2 from x 600 for COPY / A0 (the pixel either side must stay as
 * the background left it), 16 x 2 at (608,310) for FILL.
 *
 * READ IT LIKE THIS. Lines "SRC", "BG" (the backgrounds), then per kind and m two rows of halfwords in hex. The model (src/psx.js)
 * for a copy and an upload: m bit 1 keeps a destination pixel with bit 15 (the background's odd pixels), m bit 0 ORs 8000h into
 * every pixel written; a fill ignores both. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-copy-mask1 --emu --lock`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP0R    (*(volatile uint32_t*)0x1F801810)
#define GPUREAD (*(volatile uint32_t*)0x1F801810)
#define GP1R    (*(volatile uint32_t*)0x1F801814)
#define GPUSTAT (*(volatile uint32_t*)0x1F801814)

static void waitIdle() { for (int i = 0; i < 2000000 && (GPUSTAT & 0x14000000u) != 0x14000000u; i++) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

static const int W = 10, H = 2, SX = 512, SY = 300, DX = 601, DY = 302, FX = 608, FY = 310, FW = 16;
static uint16_t src[W * H], bg[W * H], fbg[FW * H];

static void upload(int x, int y, int w, int h, const uint16_t* p) {   /* GP0(A0h); an odd count padded with 0 (ignored) */
    waitIdle();
    GP0R = 0xA0000000u; GP0R = xy(x, y); GP0R = xy(w, h);
    const int n = w * h;
    for (int i = 0; i < n; i += 2) GP0R = (uint32_t)p[i] | ((i + 1 < n ? (uint32_t)p[i + 1] : 0u) << 16);
    waitIdle();
}
static void readback(int x, int y, int w, int h, uint16_t* out) {     /* GP0(C0h) */
    waitIdle();
    GP0R = 0xC0000000u; GP0R = xy(x, y); GP0R = xy(w, h);
    for (int i = 0; i < 2000000 && !(GPUSTAT & 0x08000000u); i++) {}
    const int n = w * h;
    for (int i = 0; i < n; i += 2) { const uint32_t v = GPUREAD; out[i] = (uint16_t)v; if (i + 1 < n) out[i + 1] = (uint16_t)(v >> 16); }
    waitIdle();
}
static void mask(int m) { waitIdle(); GP0R = 0xE6000000u | (uint32_t)m; }
static void row(const char* tag, int m, const uint16_t* p, int w, int h) {
    for (int r = 0; r < h; r++) {
        if (m >= 0) printf("%s %d row %d:", tag, m, r); else printf("%s row %d:", tag, r);
        for (int i = 0; i < w; i++) printf(" %04X", (unsigned)p[r * w + i]);
        printf("\n");
    }
}

int main() {
    printf("\ngpu/gpu-copy-mask1\n");
    printf("GP0(E6h) m = 0..3 (bit 0 set, bit 1 check) under a 10x2 VRAM copy (80h) and upload (A0h) onto a background at an odd x\n");
    printf("(bit 15 on its odd pixels), and a 16x2 fill (02h, 14A5h); read back through C0h with E6h = 0. No assertions.\n\n");
    EnterCriticalSection();
    GP1R = 0x01000000u;                                     /* a clean command buffer */
    waitIdle();
    GP0R = 0xE3000000u; GP0R = 0xE4000000u | (511u << 10) | 1023u; GP0R = 0xE5000000u;
    for (int r = 0; r < H; r++) for (int i = 0; i < W; i++) {
        src[r * W + i] = (uint16_t)((((i + r * W) * 0x0421u + 0x1111u) & 0x7FFFu) | ((i % 3) == 0 ? 0x8000u : 0u));
        bg[r * W + i] = (uint16_t)((0x2200u + 0x11u * (i + r * W)) | ((i & 1) ? 0x8000u : 0u));
    }
    for (int r = 0; r < H; r++) for (int i = 0; i < FW; i++) fbg[r * FW + i] = (uint16_t)((0x3300u + i) | ((i & 1) ? 0x8000u : 0u));
    row("SRC", -1, src, W, H);
    row("BG", -1, bg, W, H);
    row("FBG", -1, fbg, FW, H);
    static uint16_t out[16 * 2];
    for (int m = 0; m < 4; m++) {                            /* the copy */
        mask(0); upload(SX, SY, W, H, src); upload(DX - 1, DY, 1, H, bg); upload(DX + W, DY, 1, H, bg); upload(DX, DY, W, H, bg);
        mask(m);
        waitIdle(); GP0R = 0x80000000u; GP0R = xy(SX, SY); GP0R = xy(DX, DY); GP0R = xy(W, H); waitIdle();
        mask(0); readback(DX - 1, DY, W + 2, H, out); row("COPY", m, out, W + 2, H);
    }
    for (int m = 0; m < 4; m++) {                            /* the upload */
        mask(0); upload(DX - 1, DY, 1, H, bg); upload(DX + W, DY, 1, H, bg); upload(DX, DY, W, H, bg);
        mask(m); upload(DX, DY, W, H, src);
        mask(0); readback(DX - 1, DY, W + 2, H, out); row("A0", m, out, W + 2, H);
    }
    for (int m = 0; m < 4; m++) {                            /* the fill */
        mask(0); upload(FX, FY, FW, H, fbg);
        mask(m); waitIdle(); GP0R = 0x02282828u; GP0R = xy(FX, FY); GP0R = xy(FW, H); waitIdle();   /* 282828h: 14A5h (5, 5, 5) */
        mask(0); readback(FX, FY, FW, H, out); row("FILL", m, out, FW, H);
    }
    mask(0);
    printf("gpu/gpu-copy-mask1: Done.\n");
    for (;;) {}
}
