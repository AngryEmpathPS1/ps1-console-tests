/*
 * gpu/gpu-a0-lose - which CPU-fed GP0 word after a GP0(A0h) upload does the console lose, and in what window? (the GPU session,
 * 2026-12-07; the SCPH-7001 scoreboard r3-408)
 *
 * WHY. hwtests/gpu-a0-last on the SCPH-7001, 9001 and PSone (every run alike): a polygon stored right behind a CPU-fed upload, the
 * fuzz case's lui/ori/sw a word, waits for ever with a word missing - 900011-0's triangle behind a 6 x 3 upload warm and cold, and
 * 900012-53's quad behind a 2 x 1 upload warm only, where the console draws 530 halfwords, about the quad's (v1, v2, v3): its first
 * vertex word gone. This core loses nothing there. This test maps the window.
 *
 * WHAT IT DOES. The fuzz host's drawing state (area (0,256)-(127,319), offset (0,256)), the area filled with 2108h. Per row, from a
 * 16-byte boundary, each word stored as the fuzz host stores it (li $1 - lui/ori - and sw to GP0):
 *   a 0      no upload: the control
 *   a 1..4   GP0(A0h) at (100,300) - 2 x 1 (1 data word), 4 x 1 (2), 16 x 1 (8), 6 x 3 (9) - its words back to back
 * then K nops (K 0 1 2 3 4 6 8 12 16 24 32 48), then the quad 283A0785h (74,8) (17,39) (123,39) (48,28) of 900012-53, its five words
 * back to back. 20,000 cycles later: stuck = GPUSTAT bit 26 still clear (a command waiting for words); then GP1(01h), the area read
 * back. m 0 the code's cache lines in (a pass on RAM words first), m 1 fetched again (FlushCache). Display off.
 *   Q i      the reference: the quad with its word i left out (i 0-4) and nothing else, read back the same way - which n means which word
 *
 * READ IT LIKE THIS. R a K m n stuck: n the area's halfwords that are not 2108h (the upload writes 2, 4, 16 or 18 of them); the quad
 * whole is n = 1,588 + the upload's. Q i n stuck: the same for the reference rows. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-a0-lose.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));
static void __attribute__((noinline)) biosFlushCache() { __asm__ volatile("li $9, 0x44\nli $8, 0xA0\njalr $8\nnop\n" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory"); }
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }

#define W(v) "li $1, " #v "\nsw $1, 0x810(%0)\n"
#define UP1 W(0xA0000000) W(0x012C0064) W(0x00010002) W(0x70E80186)
#define UP2 W(0xA0000000) W(0x012C0064) W(0x00010004) W(0x70E80186) W(0x11112222)
#define UP3 W(0xA0000000) W(0x012C0064) W(0x00010010) W(0x70E80186) W(0x11112222) W(0x33334444) W(0x55556666) W(0x77778888) W(0x1234ABCD) W(0x4321DCBA) W(0x0F0F7070)
#define UP4 W(0xA0000000) W(0x012C0064) W(0x00030006) W(0xE92894A5) W(0x8C35661B) W(0x3E34DA60) W(0x0A69935C) W(0x3843E4FD) W(0xDF50B4F3) W(0xF018B294) W(0x2F027791) W(0x5FFC8A49)
#define QUAD W(0x283A0785) W(0x0008004A) W(0x00270011) W(0x0027007B) W(0x001C0030)
#define K0 ""
#define K1 "nop\n"
#define K2 K1 K1
#define K3 K2 K1
#define K4 K2 K2
#define K6 K4 K2
#define K8 K4 K4
#define K12 K8 K4
#define K16 K8 K8
#define K24 K16 K8
#define K32 K16 K16
#define K48 K32 K16
#define SEQ(U, K) __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" U K QUAD ".set pop\n" : : "r"(base) : "$1", "memory")
#define KS(U) switch (k) { case 0: SEQ(U, K0); break; case 1: SEQ(U, K1); break; case 2: SEQ(U, K2); break; case 3: SEQ(U, K3); break; \
    case 4: SEQ(U, K4); break; case 5: SEQ(U, K6); break; case 6: SEQ(U, K8); break; case 7: SEQ(U, K12); break; case 8: SEQ(U, K16); break; \
    case 9: SEQ(U, K24); break; case 10: SEQ(U, K32); break; default: SEQ(U, K48); break; }
static const int KV[12] = {0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48};
static void __attribute__((noinline)) fire(uint32_t base, int a, int k) {
    switch (a) { case 0: KS(""); break; case 1: KS(UP1); break; case 2: KS(UP2); break; case 3: KS(UP3); break; default: KS(UP4); break; }
}
#define Q(i, S) case i: __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" S ".set pop\n" : : "r"(base) : "$1", "memory"); break;
static void __attribute__((noinline)) fireQ(uint32_t base, int i) {
    switch (i) {
        Q(0, W(0x0008004A) W(0x00270011) W(0x0027007B) W(0x001C0030))
        Q(1, W(0x283A0785) W(0x00270011) W(0x0027007B) W(0x001C0030))
        Q(2, W(0x283A0785) W(0x0008004A) W(0x0027007B) W(0x001C0030))
        Q(3, W(0x283A0785) W(0x0008004A) W(0x00270011) W(0x001C0030))
        default: __asm__ volatile(".set push\n.set noreorder\n.set noat\n" W(0x283A0785) W(0x0008004A) W(0x00270011) W(0x0027007B) ".set pop\n" : : "r"(base) : "$1", "memory"); break;
    }
}

static void prep() {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
}
static void finish(uint32_t *n, int *stuck) {
    waitT2(20000);
    *stuck = (read32(GP1) & 0x04000000u) ? 0 : 1;
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    waitT2(2000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0;
    for (int j = 0; j < 64 * 64; j++) { const uint32_t v = read32(GP0); if ((v & 0xFFFF) != 0x2108u) c++; if ((v >> 16) != 0x2108u) c++; }
    *n = c;
}

int main() {
    printf("\ngpu/gpu-a0-lose\n");
    printf("R a K m n stuck: upload a (0 none; 1-4 GP0(A0h) of 1, 2, 8, 9 data words), K nops, 900012-53's quad, each word stored\n");
    printf("as the fuzz host does; n the area's halfwords not the fill (the quad whole: 1,588 + the upload's 2/4/16/18), stuck = GPUSTAT\n");
    printf("bit 26 clear 20,000 cycles on. m 1 the code fetched again. Q i n stuck: the quad with word i left out. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    uint32_t n; int stuck;
    for (int i = 0; i < 5; i++) { prep(); fireQ(0x1F801000u, i); finish(&n, &stuck); printf("Q %d %u %d\n", i, (unsigned)n, stuck); }
    for (int pass = 0; pass < 2; pass++)
        for (int m = 0; m < 2; m++) for (int a = 0; a < 5; a++) for (int k = 0; k < 12; k++) {
            prep();
            fire((uint32_t)&dummy[0], a, k);
            if (m) biosFlushCache();
            waitT2(2000);
            fire(0x1F801000u, a, k);
            finish(&n, &stuck);
            printf("R %d %d %d %u %d\n", a, KV[k], m, (unsigned)n, stuck);
        }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-a0-lose: Done.\n");
    for (;;) VSync(0);
}
