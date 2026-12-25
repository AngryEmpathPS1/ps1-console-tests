/*
 * cpu/rom-stores - a run of 0 to 12 stores in a row in ROM code (clock-map, 2026-12-23)
 *
 * WHY. hwtests/rom-clock: printf's prologue has eight sw in a row, and on the consoles they cost 1 2 1 2 1 2 1 2 cycles over their fetches; the emulator charged 1 2 2 2 2 2 2 2. Is it every second store of a run, whatever the length?
 *
 * WHAT IT DOES. The BIOS's setjmp (BFC02240h) is twelve `sw` to twelve words from a0 on, then `addu v0, zero, zero; jr ra; nop`. It is entered n stores before the end of the run, n from 0 to 12, from cached code; Timer 2 at the system clock right before the
 * call and right behind it. Interrupts off, 4,096 runs a row, each behind a random number of no-ops (0 to 255), so the DRAM refresh is met at every place. a0: R a RAM buffer, S the scratchpad, U the RAM buffer through KSEG1.
 * A line: the buffer, n, the commonest value, then value:runs. The ROM's words are compared first: "rom 0" says this BIOS has another routine there, and the rows mean nothing.
 * There are no assertions - compare against your emulator.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" uint32_t rs_run(void* to, void* buf, void* from);
/* a0 the address to call, a1 the buffer, a2 where in the no-ops to begin. Back: Timer 2's advance */
__asm__(".text\n.set push\n.set noreorder\n.balign 2048\n.global rs_run\nrs_run:\n  move $t9, $a0\n  move $a0, $a1\n  move $t7, $ra\n  lui $t8, 0x1F80\n  jr $a2\n  nop\n"
        ".global rs_nops\nrs_nops:\n.rept 256\n  nop\n.endr\n  lhu $t6, 0x1120($t8)\n  nop\n  nop\n  jalr $t9\n  nop\n  lhu $t5, 0x1120($t8)\n  nop\n  nop\n  jr $t7\n  subu $v0, $t5, $t6\n.set pop\n");
extern "C" uint32_t rs_nops[];
static uint32_t buf[16] __attribute__((aligned(256)));
static uint16_t v[1024];

int main() {
    printf("\ncpu/rom-stores\n");
    printf("The BIOS's setjmp entered 0 to 12 stores before the end of its run, 4096 runs at random places of the refresh: commonest, then value:runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint32_t* const r = (const uint32_t*)0xBFC02240;
    static const uint32_t w[15] = { 0xAC9F0000, 0xAC9C002C, 0xAC9D0004, 0xAC9E0008, 0xAC90000C, 0xAC910010, 0xAC920014, 0xAC930018, 0xAC94001C, 0xAC950020, 0xAC960024, 0xAC970028, 0x00001021, 0x03E00008, 0 };
    bool ok = true; for (int i = 0; i < 15; i++) if (r[i] != w[i]) ok = false;
    printf("rom %d\n", ok);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int a = 0; a < 3; a++) for (int n = 0; n <= 12; n++) {
        void* const b = a == 0 ? (void*)buf : a == 1 ? (void*)0x1F800000 : (void*)((uint32_t)buf | 0xA0000000);
        for (int i = 0; i < 1024; i++) v[i] = 0;
        rs_run((void*)(r + 12 - n), b, rs_nops);
        uint32_t x = 0x1234567;
        for (int i = 0; i < 4096; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; const uint32_t t = rs_run((void*)(r + 12 - n), b, rs_nops + (x >> 24)) & 0xFFFF; v[t > 1023 ? 1023 : t]++; }
        int m = 0; for (int i = 0; i < 1024; i++) if (v[i] > v[m]) m = i;
        printf("%c n %d : %d |", "RSU"[a], n, m); for (int i = 0; i < 1024; i++) if (v[i]) printf(" %d:%d", i, v[i]); printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/rom-stores: Done.\n");
    for (;;) VSync(0);
}
