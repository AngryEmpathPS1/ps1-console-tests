/*
 * cpu/cold-own - 240 blocks of cold code with a store to RAM and a read of the same 64 bytes right behind it. (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The read has to wait for the store, the store for a line of code that is on its way, and the line lets a read that asked first go ahead. The model of cold code stood still for ever where all three meet, and no test or fuzz case had the shape: which of them goes first?
 *
 * WHAT IT DOES. hwtests/cold-slot's harness and notation, and la: a read of the 64-byte block the stores to page A go to (sA 40h on, la 7Ch; lA reads 80h on). [another access] sA [no-op] la [another access], the store at each word of a line, all lines cold.
 *   A line: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> |
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-own --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 160
enum { LUI = 0x0F, LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, LWC2 = 0x32, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, T8 = 24, T9 = 25 };
extern "C" { void ce_flush(void); void ce_call(void* code); void ce_cu2(void); extern uint32_t ce_out[8]; extern uint8_t ce_data[]; }
/* the registers a block finds: s0 data A, s3 data B (another DRAM page), s1 the scratchpad, s2 1F801000h, s4 the BIOS, t9 the results; t8 the way back */
__asm__(".text\n.set push\n.set noreorder\n.set noat\n"
    ".global ce_flush\nce_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global ce_cu2\nce_cu2:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".balign 16\n.global ce_call\nce_call:\n  addiu $sp, $sp, -32\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n  sw $s3, 16($sp)\n  sw $s4, 20($sp)\n"
    "  lui $s0, %hi(ce_data)\n  addiu $s0, $s0, %lo(ce_data)\n  lui $s3, 1\n  addiu $s3, $s3, -32768\n  addu $s3, $s3, $s0\n  lui $s1, 0x1F80\n  lui $s2, 0x1F80\n  ori $s2, $s2, 0x1000\n  lui $s4, 0x9FC0\n  lui $t9, %hi(ce_out)\n  addiu $t9, $t9, %lo(ce_out)\n"
    "  li $t0, 24\n1:\n  bnez $t0, 1b\n  addiu $t0, $t0, -1\n  jalr $t8, $a0\n  nop\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  lw $s3, 16($sp)\n  lw $s4, 20($sp)\n  jr $ra\n  addiu $sp, $sp, 32\n.set pop\n"
    ".data\n.balign 16\n.global ce_out\nce_out:\n  .space 32\n.bss\n.balign 2048\n.global ce_data\nce_data:\n  .space 36864\n.text\n");

static uint32_t pool[3 * 1024] __attribute__((aligned(4096)));
static uint32_t* code; static uint32_t* alias;   /* alias: 4 KB behind code, the same cache lines */
static uint8_t cold[128]; static int n;
typedef void (*Fn)(void);
static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t im) { return (op << 26) | (rs << 21) | (rt << 16) | (im & 0xFFFF); }
static uint32_t R(uint32_t rs, uint32_t rt, uint32_t rd, uint32_t f) { return (rs << 21) | (rt << 16) | (rd << 11) | f; }
static uint32_t MTC2(uint32_t rt, uint32_t rd) { return (0x12u << 26) | (4u << 21) | (rt << 16) | (rd << 11); }
static uint32_t MV(uint32_t rd, uint32_t rs) { return R(rs, 0, rd, 0x21); }
static uint32_t TM(uint32_t rt) { return I(LHU, S2, rt, 0x120); }
static void line(int c, uint32_t a = 0, uint32_t b = 0, uint32_t d = 0, uint32_t e = 0) { cold[n >> 2] = c; code[n++] = a; code[n++] = b; code[n++] = d; code[n++] = e; }
static void word(int at, uint32_t x) { code[at] = x; }
static void begin() { n = 0; for (int i = 0; i < 128; i++) cold[i] = 0; }
/* two closing reads: c 0 in two cold lines, c 1 in cached lines behind one cold; then the results go out */
static void finish(int c) {
    if (c == 0) { line(1, 0, TM(A0)); line(1, 0, TM(V1)); }
    else { line(1); line(0); line(0, 0, 0, 0, TM(A0)); line(0, 0, 0, 0, TM(V1)); }
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8), I(SW, T9, A1, 12)); line(0, I(SW, T9, A2, 16), I(SW, T9, A3, 20), I(SW, T9, T6, 24), I(SW, T9, T7, 28)); line(0, R(T8, 0, 0, 0x08));
}
static uint16_t best[8];
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    static uint16_t got[RUNS][8]; int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        for (volatile int z = 0; z < (r & 31); z++) {}
        ce_call(code);
        if (!r) continue;
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]);
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 8; i++) best[i] = got[top][i];
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    ceRun(list, c);
}
static const char* const X[] = {
    "N001 C sA la - -",
    "N002 C - sA la -",
    "N003 C - - sA la",
    "N004 C - - - sA / C la - - -",
    "N005 C sA la sA -",
    "N006 C - sA la sA",
    "N007 C - - sA la / C sA - - -",
    "N008 C - - - sA / C la sA - -",
    "N009 C sA la sB -",
    "N010 C - sA la sB",
    "N011 C - - sA la / C sB - - -",
    "N012 C - - - sA / C la sB - -",
    "N013 C sA la lB -",
    "N014 C - sA la lB",
    "N015 C - - sA la / C lB - - -",
    "N016 C - - - sA / C la lB - -",
    "N017 C sA la - sB",
    "N018 C - sA la - / C sB - - -",
    "N019 C - - sA la / C - sB - -",
    "N020 C - - - sA / C la - sB -",
    "N021 C sA la - lA",
    "N022 C - sA la - / C lA - - -",
    "N023 C - - sA la / C - lA - -",
    "N024 C - - - sA / C la - lA -",
    "N025 C sA - la -",
    "N026 C - sA - la",
    "N027 C - - sA - / C la - - -",
    "N028 C - - - sA / C - la - -",
    "N029 C sA - la sA",
    "N030 C - sA - la / C sA - - -",
    "N031 C - - sA - / C la sA - -",
    "N032 C - - - sA / C - la sA -",
    "N033 C sA - la sB",
    "N034 C - sA - la / C sB - - -",
    "N035 C - - sA - / C la sB - -",
    "N036 C - - - sA / C - la sB -",
    "N037 C sA - la lB",
    "N038 C - sA - la / C lB - - -",
    "N039 C - - sA - / C la lB - -",
    "N040 C - - - sA / C - la lB -",
    "N041 C sA - la - / C sB - - -",
    "N042 C - sA - la / C - sB - -",
    "N043 C - - sA - / C la - sB -",
    "N044 C - - - sA / C - la - sB",
    "N045 C sA - la - / C lA - - -",
    "N046 C - sA - la / C - lA - -",
    "N047 C - - sA - / C la - lA -",
    "N048 C - - - sA / C - la - lA",
    "N049 C - - - sA / C sA la - -",
    "N050 C sA sA la -",
    "N051 C - sA sA la",
    "N052 C - - sA sA / C la - - -",
    "N053 C - - - sA / C sA la sA -",
    "N054 C sA sA la sA",
    "N055 C - sA sA la / C sA - - -",
    "N056 C - - sA sA / C la sA - -",
    "N057 C - - - sA / C sA la sB -",
    "N058 C sA sA la sB",
    "N059 C - sA sA la / C sB - - -",
    "N060 C - - sA sA / C la sB - -",
    "N061 C - - - sA / C sA la lB -",
    "N062 C sA sA la lB",
    "N063 C - sA sA la / C lB - - -",
    "N064 C - - sA sA / C la lB - -",
    "N065 C - - - sA / C sA la - sB",
    "N066 C sA sA la - / C sB - - -",
    "N067 C - sA sA la / C - sB - -",
    "N068 C - - sA sA / C la - sB -",
    "N069 C - - - sA / C sA la - lA",
    "N070 C sA sA la - / C lA - - -",
    "N071 C - sA sA la / C - lA - -",
    "N072 C - - sA sA / C la - lA -",
    "N073 C - - - sA / C sA - la -",
    "N074 C sA sA - la",
    "N075 C - sA sA - / C la - - -",
    "N076 C - - sA sA / C - la - -",
    "N077 C - - - sA / C sA - la sA",
    "N078 C sA sA - la / C sA - - -",
    "N079 C - sA sA - / C la sA - -",
    "N080 C - - sA sA / C - la sA -",
    "N081 C - - - sA / C sA - la sB",
    "N082 C sA sA - la / C sB - - -",
    "N083 C - sA sA - / C la sB - -",
    "N084 C - - sA sA / C - la sB -",
    "N085 C - - - sA / C sA - la lB",
    "N086 C sA sA - la / C lB - - -",
    "N087 C - sA sA - / C la lB - -",
    "N088 C - - sA sA / C - la lB -",
    "N089 C - - - sA / C sA - la - / C sB - - -",
    "N090 C sA sA - la / C - sB - -",
    "N091 C - sA sA - / C la - sB -",
    "N092 C - - sA sA / C - la - sB",
    "N093 C - - - sA / C sA - la - / C lA - - -",
    "N094 C sA sA - la / C - lA - -",
    "N095 C - sA sA - / C la - lA -",
    "N096 C - - sA sA / C - la - lA",
    "N097 C - - - sB / C sA la - -",
    "N098 C sB sA la -",
    "N099 C - sB sA la",
    "N100 C - - sB sA / C la - - -",
    "N101 C - - - sB / C sA la sA -",
    "N102 C sB sA la sA",
    "N103 C - sB sA la / C sA - - -",
    "N104 C - - sB sA / C la sA - -",
    "N105 C - - - sB / C sA la sB -",
    "N106 C sB sA la sB",
    "N107 C - sB sA la / C sB - - -",
    "N108 C - - sB sA / C la sB - -",
    "N109 C - - - sB / C sA la lB -",
    "N110 C sB sA la lB",
    "N111 C - sB sA la / C lB - - -",
    "N112 C - - sB sA / C la lB - -",
    "N113 C - - - sB / C sA la - sB",
    "N114 C sB sA la - / C sB - - -",
    "N115 C - sB sA la / C - sB - -",
    "N116 C - - sB sA / C la - sB -",
    "N117 C - - - sB / C sA la - lA",
    "N118 C sB sA la - / C lA - - -",
    "N119 C - sB sA la / C - lA - -",
    "N120 C - - sB sA / C la - lA -",
    "N121 C - - - sB / C sA - la -",
    "N122 C sB sA - la",
    "N123 C - sB sA - / C la - - -",
    "N124 C - - sB sA / C - la - -",
    "N125 C - - - sB / C sA - la sA",
    "N126 C sB sA - la / C sA - - -",
    "N127 C - sB sA - / C la sA - -",
    "N128 C - - sB sA / C - la sA -",
    "N129 C - - - sB / C sA - la sB",
    "N130 C sB sA - la / C sB - - -",
    "N131 C - sB sA - / C la sB - -",
    "N132 C - - sB sA / C - la sB -",
    "N133 C - - - sB / C sA - la lB",
    "N134 C sB sA - la / C lB - - -",
    "N135 C - sB sA - / C la lB - -",
    "N136 C - - sB sA / C - la lB -",
    "N137 C - - - sB / C sA - la - / C sB - - -",
    "N138 C sB sA - la / C - sB - -",
    "N139 C - sB sA - / C la - sB -",
    "N140 C - - sB sA / C - la - sB",
    "N141 C - - - sB / C sA - la - / C lA - - -",
    "N142 C sB sA - la / C - lA - -",
    "N143 C - sB sA - / C la - lA -",
    "N144 C - - sB sA / C - la - lA",
    "N145 C - - sB sB / C sA la - -",
    "N146 C - - - sB / C sB sA la -",
    "N147 C sB sB sA la",
    "N148 C - sB sB sA / C la - - -",
    "N149 C - - sB sB / C sA la sA -",
    "N150 C - - - sB / C sB sA la sA",
    "N151 C sB sB sA la / C sA - - -",
    "N152 C - sB sB sA / C la sA - -",
    "N153 C - - sB sB / C sA la sB -",
    "N154 C - - - sB / C sB sA la sB",
    "N155 C sB sB sA la / C sB - - -",
    "N156 C - sB sB sA / C la sB - -",
    "N157 C - - sB sB / C sA la lB -",
    "N158 C - - - sB / C sB sA la lB",
    "N159 C sB sB sA la / C lB - - -",
    "N160 C - sB sB sA / C la lB - -",
    "N161 C - - sB sB / C sA la - sB",
    "N162 C - - - sB / C sB sA la - / C sB - - -",
    "N163 C sB sB sA la / C - sB - -",
    "N164 C - sB sB sA / C la - sB -",
    "N165 C - - sB sB / C sA la - lA",
    "N166 C - - - sB / C sB sA la - / C lA - - -",
    "N167 C sB sB sA la / C - lA - -",
    "N168 C - sB sB sA / C la - lA -",
    "N169 C - - sB sB / C sA - la -",
    "N170 C - - - sB / C sB sA - la",
    "N171 C sB sB sA - / C la - - -",
    "N172 C - sB sB sA / C - la - -",
    "N173 C - - sB sB / C sA - la sA",
    "N174 C - - - sB / C sB sA - la / C sA - - -",
    "N175 C sB sB sA - / C la sA - -",
    "N176 C - sB sB sA / C - la sA -",
    "N177 C - - sB sB / C sA - la sB",
    "N178 C - - - sB / C sB sA - la / C sB - - -",
    "N179 C sB sB sA - / C la sB - -",
    "N180 C - sB sB sA / C - la sB -",
    "N181 C - - sB sB / C sA - la lB",
    "N182 C - - - sB / C sB sA - la / C lB - - -",
    "N183 C sB sB sA - / C la lB - -",
    "N184 C - sB sB sA / C - la lB -",
    "N185 C - - sB sB / C sA - la - / C sB - - -",
    "N186 C - - - sB / C sB sA - la / C - sB - -",
    "N187 C sB sB sA - / C la - sB -",
    "N188 C - sB sB sA / C - la - sB",
    "N189 C - - sB sB / C sA - la - / C lA - - -",
    "N190 C - - - sB / C sB sA - la / C - lA - -",
    "N191 C sB sB sA - / C la - lA -",
    "N192 C - sB sB sA / C - la - lA",
    "N193 C - - - lB / C sA la - -",
    "N194 C lB sA la -",
    "N195 C - lB sA la",
    "N196 C - - lB sA / C la - - -",
    "N197 C - - - lB / C sA la sA -",
    "N198 C lB sA la sA",
    "N199 C - lB sA la / C sA - - -",
    "N200 C - - lB sA / C la sA - -",
    "N201 C - - - lB / C sA la sB -",
    "N202 C lB sA la sB",
    "N203 C - lB sA la / C sB - - -",
    "N204 C - - lB sA / C la sB - -",
    "N205 C - - - lB / C sA la lB -",
    "N206 C lB sA la lB",
    "N207 C - lB sA la / C lB - - -",
    "N208 C - - lB sA / C la lB - -",
    "N209 C - - - lB / C sA la - sB",
    "N210 C lB sA la - / C sB - - -",
    "N211 C - lB sA la / C - sB - -",
    "N212 C - - lB sA / C la - sB -",
    "N213 C - - - lB / C sA la - lA",
    "N214 C lB sA la - / C lA - - -",
    "N215 C - lB sA la / C - lA - -",
    "N216 C - - lB sA / C la - lA -",
    "N217 C - - - lB / C sA - la -",
    "N218 C lB sA - la",
    "N219 C - lB sA - / C la - - -",
    "N220 C - - lB sA / C - la - -",
    "N221 C - - - lB / C sA - la sA",
    "N222 C lB sA - la / C sA - - -",
    "N223 C - lB sA - / C la sA - -",
    "N224 C - - lB sA / C - la sA -",
    "N225 C - - - lB / C sA - la sB",
    "N226 C lB sA - la / C sB - - -",
    "N227 C - lB sA - / C la sB - -",
    "N228 C - - lB sA / C - la sB -",
    "N229 C - - - lB / C sA - la lB",
    "N230 C lB sA - la / C lB - - -",
    "N231 C - lB sA - / C la lB - -",
    "N232 C - - lB sA / C - la lB -",
    "N233 C - - - lB / C sA - la - / C sB - - -",
    "N234 C lB sA - la / C - sB - -",
    "N235 C - lB sA - / C la - sB -",
    "N236 C - - lB sA / C - la - sB",
    "N237 C - - - lB / C sA - la - / C lA - - -",
    "N238 C lB sA - la / C - lA - -",
    "N239 C - lB sA - / C la - lA -",
    "N240 C - - lB sA / C - la - lA",
};
static uint32_t block(const char* s, int c) {   /* the words of one shape, the frame round it; returns the checksum */
    static const int VR[4] = { A1, A2, A3, T6 };
    int ld = 0, st = 0, tn = 0, last = T0; uint32_t w[4]; int k = 0, co = -1;
    begin(); line(1); line(1); line(1); for (int i = 0; i < 7; i++) line(0); line(0, TM(T7), 0, MV(V0, T7));
    while (*s && *s != ' ') s++;
    for (;;) {
        while (*s == ' ') s++;
        const char a = *s, b = a ? s[1] : 0;
        if (!a || a == '/') { while (k < 4) w[k++] = 0; line(co, w[0], w[1], w[2], w[3]); k = 0; co = -1; if (!a) break; s++; continue; }
        if (co < 0) { co = a == 'C'; s++; continue; }
        uint32_t x = 0;
        if (a == 'l' && b == 'a') { last = T0 + ld++ % 6; x = I(LW, S0, last, 0x7C); }
        else if (a == 'l') { last = T0 + ld % 6; x = b == 'S' ? I(LW, S1, last, 0x20) : I(LW, b == 'A' ? S0 : S3, last, 0x80 + 4 * ld); ld++; }
        else if (a == 'I') { last = T0 + ld++ % 6; x = I(LHU, S2, last, 0x070); }
        else if (a == 'T') { if (tn < 4) last = VR[tn]; else last = T0 + ld++ % 6; tn++; x = TM(last); }
        else if (a == 's') { x = b == 'S' ? I(SW, S1, 0, 0x20) : I(SW, b == 'A' ? S0 : S3, 0, 0x40 + 4 * st++); }
        else if (a == 'u') x = R(last, last, 1, 0x25);
        else if (a == 't') x = I(SH, S2, 0, 0x108);
        else if (a == 'j') { x = I(4, 0, 0, (uint32_t)(((b - '0') * 4 + (s[2] - '0')) - (k + 1))); s++; }
        w[k++] = x; s += b && b != ' ' ? 2 : 1;
    }
    finish(c);
    uint32_t h = 0x811C9DC5u; for (int i = 0; i < n; i++) h = (h ^ code[i]) * 0x01000193u; for (int i = 0; i < n >> 2; i++) h = (h ^ cold[i]) * 0x01000193u;
    return h;
}

int main() {
    printf("\ncpu/cold-own\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. The most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (const char* const s : X) for (int c = 0; c < 2; c++) {
        const uint32_t h = block(s, c); run();
        int t = 0; for (const char* p = s; *p; p++) t += *p == 'T';
        printf("X %.4s c%d h%08x %d %d |", s, c, (unsigned)h, best[2], best[1]); for (int i = 0; i < t && i < 4; i++) printf(" %d", best[3 + i]); printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-own: Done.\n");
    for (;;) VSync(0);
}
