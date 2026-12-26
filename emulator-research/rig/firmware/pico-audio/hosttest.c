/*
 * pico-audio/hosttest.c - block.h, stream.h AND dac.h RUN ON THE PC (2026-10-30; dac.h 2026-11-10). tools/picoaudiobuild.js
 * builds and runs this in the Docker image's gcc on every build; a failure stops the build.
 *
 *   hosttest         the ring against a fake DMA and a fake USB: blocks in order across laps, contents whole, overruns
 *                    skipped, counted and flagged, the DMA never within a block of what is being read; the loopback's tables:
 *                    each tone on its bin, its channel and its level, nothing past the cap at any level asked for, and the
 *                    switch between tables against a fake DMA: a table being read is never written, every request plays
 *   hosttest blocks  writes three blocks for tools/audiocaptest.js: a pattern block, one of PIO words, one with a stray bit
 *   hosttest dac     writes four tables for tools/audiocaptest.js: the tone, the left and right multitones at -10 dBFS, and
 *                    the tone asked for at 0 dB, which the cap holds to -6.02
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "stream.h"
#include "dac.h"

static uint32_t ring[RING_WORDS];
static stream_t s;
static uint64_t wordsWritten;      /* the fake DMA's own count */
static uint32_t room = 1u << 20;
static uint64_t delivered, lastSeq;
static int seen, flagsSeen, failures;
static uint32_t stepMax = 60;

static void fail(const char *what, unsigned long long v) { if (failures++ < 10) printf("  FAIL: %s (%llu)\n", what, v); }

/* Each word holds its own number since power-up, as the top 24 bits a sample has: a block's contents name the block. */
static void dma(uint32_t words) {
    for (uint32_t i = 0; i < words; i++, wordsWritten++) ring[wordsWritten % RING_WORDS] = (uint32_t)wordsWritten << 8;
}
static void poll(void) {
    /* the DMA's write address, in words; a whole lap's end reads as the end address for a moment */
    const uint32_t i = (uint32_t)(wordsWritten % RING_WORDS);
    streamPoll(&s, (i == 0 && wordsWritten) ? RING_WORDS : i);
}

uint32_t streamTxRoom(void) { return room; }
void streamTxWrite(const uint8_t *b, uint32_t n) {
    if (n != BLOCK_BYTES) { fail("write size", n); return; }
    if (memcmp(b, "PSXB", 4)) fail("magic", 0);
    const uint32_t seq = b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16 | (uint32_t)b[7] << 24;
    const uint8_t flags = b[10];
    const uint64_t block = s.baseBlock + seq;
    if (seen && seq <= lastSeq) fail("sequence went backwards", seq);
    if (seen && seq != lastSeq + 1 && !(flags & BLOCK_OVERRUN)) fail("a gap with no overrun flag", seq);
    if (seen && seq == lastSeq + 1 && (flags & BLOCK_OVERRUN)) fail("an overrun flag with no gap", seq);
    /* The DMA is at wordsWritten: it must be at least a block short of lapping onto this block. */
    if (wordsWritten - block * BLOCK_WORDS > RING_WORDS - BLOCK_WORDS) fail("the DMA reached a block being read", block);
    if (!(flags & BLOCK_PATTERN)) for (uint32_t i = 0; i < 2 * BLOCK_FRAMES; i++) {
        const uint8_t *p = b + BLOCK_HEADER + 3 * i;
        const uint32_t v = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16, want = (uint32_t)(block * BLOCK_WORDS + i) & 0xFFFFFF;
        if (v != want) { fail("a sample out of place", i); break; }
    }
    flagsSeen |= flags; seen = 1; lastSeq = seq; delivered++;
}

static void reset(void) {
    memset(&s, 0, sizeof s); memset(ring, 0, sizeof ring);
    wordsWritten = 0; delivered = 0; seen = 0; flagsSeen = 0; lastSeq = 0; room = 1u << 20;
}
/* A noise-like step: the poll must not care how far the DMA moved. The real loop passes thousands of times a block; 60 words, a
 * tenth of a block, is a slow one, and leaves the sender room to catch up after a stall. */
static uint32_t step(void) { static uint32_t x = 12345; x = x * 1103515245u + 12345u; return 1 + (x >> 16) % stepMax; }

static void run(uint64_t blocks) {
    const uint64_t end = wordsWritten + blocks * BLOCK_WORDS;
    while (wordsWritten < end) { dma(step()); poll(); if (s.streaming) streamPump(&s, ring); }
}

/* ---- dac.h ---- */
static int32_t tab[DAC_WORDS];

/* The amplitude of bin k in channel c of a table, as a fraction of full scale: one bin of a DFT. */
static double binAmp(const int32_t *t, int c, uint32_t k) {
    double re = 0, im = 0;
    for (uint32_t n = 0; n < DAC_FRAMES; n++) {
        const double v = t[2 * n + c] / 2147483648.0, a = 6.283185307179586 * ((k * n) % DAC_FRAMES) / DAC_FRAMES;
        re += v * cos(a); im -= v * sin(a);
    }
    return 2 * sqrt(re * re + im * im) / DAC_FRAMES;
}
static int32_t peakOf(const int32_t *t, int c) {
    int32_t p = 0;
    for (uint32_t n = 0; n < DAC_FRAMES; n++) { const int32_t v = t[2 * n + c] < 0 ? -t[2 * n + c] : t[2 * n + c]; if (v > p) p = v; }
    return p;
}
static uint64_t sumOf(const int32_t *t) { uint64_t h = 1469598103934665603ull; for (uint32_t i = 0; i < DAC_WORDS; i++) h = (h ^ (uint32_t)t[i]) * 1099511628211ull; return h; }

static void dacTables(void) {
    if (dacSin[0] != 0 || dacSin[DAC_FRAMES / 4] != 2147483647 || dacSin[3 * DAC_FRAMES / 4] != -2147483647) fail("the sine table", 0);
    const double a10 = pow(10, -0.5);
    dacFill(tab, DAC_TONE, 10);
    if (fabs(binAmp(tab, 0, DAC_TONE_L) - a10) > 1e-7) fail("the tone's left level", 0);
    if (fabs(binAmp(tab, 1, DAC_TONE_R) - a10) > 1e-7) fail("the tone's right level", 0);
    if (binAmp(tab, 0, DAC_TONE_R) > 1e-8 || binAmp(tab, 1, DAC_TONE_L) > 1e-8) fail("a tone on the other channel", 0);
    if (binAmp(tab, 0, DAC_TONE_L + 1) > 1e-8 || binAmp(tab, 0, 2 * DAC_TONE_L) > 1e-8) fail("the tone off its bin", 0);
    /* THE CAP: whatever level is asked for, nothing past -6.02 dBFS; and asked for 6 or less, the tone is AT the cap, not
     * clipped against it (a clipped one would be louder in its harmonics) */
    for (int lv = -40; lv <= 8; lv++) {
        dacFill(tab, DAC_TONE, lv);
        if (peakOf(tab, 0) > DAC_CAP || peakOf(tab, 1) > DAC_CAP) fail("a tone past the cap", (unsigned long long)(lv + 100));
        dacFill(tab, DAC_MULTI_L, lv);
        if (peakOf(tab, 0) > DAC_CAP) fail("a multitone past the cap", (unsigned long long)(lv + 100));
    }
    dacFill(tab, DAC_TONE, 0);
    if (peakOf(tab, 0) < DAC_CAP - 2) fail("the capped tone's peak", (unsigned long long)peakOf(tab, 0));
    if (binAmp(tab, 0, 3 * DAC_TONE_L) > 1e-8) fail("the capped tone clipped", 0);
    /* the multitone: every tone on its bin at a 31st of the level, on its own channel, the other channel silent */
    for (int side = 0; side < 2; side++) {
        dacFill(tab, side ? DAC_MULTI_R : DAC_MULTI_L, 10);
        for (uint32_t i = 0; i < DAC_MULTI; i++)
            if (fabs(binAmp(tab, side, dacMultiBins[i]) - a10 / DAC_MULTI) > 1e-7) { fail("a multitone level", i); break; }
        if (peakOf(tab, 1 - side)) fail("the multitone's silent channel", (unsigned long long)side);
        if (peakOf(tab, side) > (int32_t)dacAmp(10)) fail("the multitone past its level", (unsigned long long)side);
        if (binAmp(tab, side, 1000) > 1e-8) fail("the multitone off its bins", (unsigned long long)side);
    }
    for (uint32_t i = 1; i < DAC_MULTI; i++) if (dacMultiBins[i] <= dacMultiBins[i - 1]) fail("the multitone's bins not rising", i);
    dacFill(tab, DAC_ZERO, 10);
    if (peakOf(tab, 0) || peakOf(tab, 1)) fail("zeros", 0);
}

/* The switch against a fake DMA: it reads the tables a few words at a time, and at a table's end shows the end address for a
 * moment before its control channel loads `next`. Requests come at random, about one every three tables, so some come while a
 * switch is still on its way. Here a fill is instant; on the Pico it takes milliseconds, so the rule that matters is the one
 * that makes it safe however long it takes: a table is written only while the DMA is set to come round to the one it is in. */
static int32_t bufs[2][DAC_WORDS];     /* as main.c's: the first table's end is the second's start */
static void switchRun(int32_t *a, int32_t *b) {
    static const uint8_t sigs[] = { DAC_TONE, DAC_MULTI_L, DAC_MULTI_R, DAC_ZERO, DAC_TONE };
    dac_t d; dacStart(&d, a, b);
    memset(a, 0, sizeof bufs[0]); memset(b, 0, sizeof bufs[0]);
    int32_t *cur = d.next;
    uint32_t pos = 0, laps = 0, x = 99, racing = 0;
    uint64_t lapSum = sumOf(cur);
    bool atEnd = false;
    for (uint32_t step = 0; step < 400000; step++) {
        x = x * 1103515245u + 12345u;
        if (atEnd) { cur = d.next; pos = 0; atEnd = false; laps++; lapSum = sumOf(cur); }   /* the control channel */
        else {
            pos += 1 + (x >> 16) % 300;
            if (pos >= DAC_WORDS) {                    /* the lap's last word read: was it the table the lap began with? */
                pos = DAC_WORDS; atEnd = true;
                if (sumOf(cur) != lapSum) fail("a table written while the DMA read it", laps);
            }
        }
        if ((x >> 8) % 300 == 0) { dacSetLevel(&d, 6 + (x >> 20) % 30); dacRequest(&d, sigs[(x >> 12) % 5]); }
        const int rd = dacReading(&d, (uintptr_t)(cur + pos));
        int32_t *const next0 = d.next;
        if (d.want && rd >= 0 && d.buf[rd] != d.next) racing++;     /* a request while the last switch is on its way */
        if (dacService(&d, rd)) {
            if (d.buf[rd] != next0) fail("a table written while the DMA was set to go on to it", laps);
            if (d.next == cur && !atEnd) fail("the table being read written", laps);
        }
    }
    if (d.fills < 300) fail("too few switches to tell", d.fills);
    if (racing < 100) fail("too few requests in a switch's way to tell", racing);
    /* the last request plays within two tables, as asked */
    dacSetLevel(&d, 13); dacRequest(&d, DAC_MULTI_R);
    for (uint32_t lap0 = laps; laps < lap0 + 3;) {
        if (atEnd) { cur = d.next; pos = 0; atEnd = false; laps++; }
        else { pos += 97; if (pos >= DAC_WORDS) { pos = DAC_WORDS; atEnd = true; } }
        dacService(&d, dacReading(&d, (uintptr_t)(cur + pos)));
    }
    const int i = cur == a ? 0 : 1;
    if (d.sig[i] != DAC_MULTI_R || d.lev[i] != 13) fail("the last request is not what plays", d.sig[i]);
    dacFill(tab, DAC_MULTI_R, 13);
    if (memcmp(tab, cur, sizeof tab)) fail("what plays is not the table asked for", 0);
}
static void dacSwitch(void) {
    switchRun(bufs[0], bufs[1]);
    switchRun(bufs[1], bufs[0]);                   /* and laid the other way round */
    dac_t d; dacStart(&d, bufs[0], bufs[1]);
    dacSetLevel(&d, 2); if (d.level != DAC_LEVEL_MIN) fail("a level under the minimum", d.level);
    dacSetLevel(&d, 250); if (d.level != DAC_LEVEL_MAX) fail("a level over the maximum", d.level);
    /* where the two tables meet the address is the second's start; the second's end is inside it; a word past, or nowhere, is not */
    const uintptr_t s0 = (uintptr_t)bufs[0], s1 = (uintptr_t)bufs[1], e1 = s1 + sizeof bufs[1];
    if (s1 != s0 + sizeof bufs[0]) fail("the tables are not end to start as main.c lays them", 0);
    if (dacReading(&d, s0) != 0 || dacReading(&d, s1 - 4) != 0 || dacReading(&d, s1) != 1 || dacReading(&d, e1) != 1) fail("dacReading at the tables' edges", 0);
    if (dacReading(&d, e1 + 4) != -1 || dacReading(&d, 0) != -1) fail("dacReading outside the tables", 0);
}

int main(int argc, char **argv) {
    dacInit();
    if (argc > 1 && !strcmp(argv[1], "dac")) {      /* the tables for tools/audiocaptest.js */
        static const uint8_t which[4] = { DAC_TONE, DAC_MULTI_L, DAC_MULTI_R, DAC_TONE };
        for (int i = 0; i < 4; i++) { dacFill(tab, which[i], i == 3 ? 0 : 10); fwrite(tab, sizeof tab, 1, stdout); }
        return 0;
    }
    if (argc > 1) {       /* the blocks for tools/audiocaptest.js */
        static uint8_t b[BLOCK_BYTES];
        static uint32_t raw[2 * BLOCK_FRAMES];
        blockPack(b, 7, 0, NULL);
        fwrite(b, 1, BLOCK_BYTES, stdout);
        for (uint32_t i = 0; i < BLOCK_FRAMES; i++) {
            raw[2 * i] = (i * 0x010203u) << 8;                 /* left: 24 bits, the low byte clear */
            raw[2 * i + 1] = (0u - (i + 1) * 0x000305u) << 8;  /* right: negative */
        }
        blockPack(b, 8, 0, raw);
        fwrite(b, 1, BLOCK_BYTES, stdout);
        raw[11] |= 0x40;
        blockPack(b, 9, BLOCK_OVERRUN, raw);
        fwrite(b, 1, BLOCK_BYTES, stdout);
        return 0;
    }

    /* Many laps, room to spare: every block, in order, whole. */
    reset(); run(5); streamStart(&s, false); run(1000);
    if (delivered < 998 || s.blocksOverrun) fail("blocks through 8 laps", delivered);
    if (s.wordsDone != wordsWritten) fail("wordsDone against the DMA's own count", s.wordsDone);

    /* The newest frame: even index, its left word just before its right. */
    const uint32_t f = streamLastFrame(&s);
    if ((f & 1) || f + 1 >= RING_WORDS) fail("last frame index", f);
    if ((ring[f] >> 8) % 2 != 0 || ring[f + 1] != ring[f] + (1u << 8)) fail("last frame's order", f);

    /* Coarse polling, past a whole block at a time: still every word counted. */
    stepMax = 1500; reset(); streamStart(&s, false); run(1000); stepMax = 60;
    if (s.wordsDone != wordsWritten) fail("wordsDone at coarse steps", s.wordsDone);

    /* A stall shorter than the ring: late, and nothing lost. */
    reset(); streamStart(&s, false); run(4); room = 0; run(RING_BLOCKS - 8); room = 1u << 20; run(RING_BLOCKS);
    if (s.blocksOverrun || (flagsSeen & BLOCK_OVERRUN)) fail("an overrun in a stall that fitted", s.blocksOverrun);

    /* A stall longer than the ring: the gap is skipped, counted and flagged, and what follows is whole. */
    reset(); streamStart(&s, false); run(4); room = 0; run(300); room = 1u << 20; run(200);
    if (!s.blocksOverrun || !(flagsSeen & BLOCK_OVERRUN)) fail("an overrun not reported", s.blocksOverrun);
    if (s.blocksOverrun + s.blocksSent < 502 || s.blocksOverrun + s.blocksSent > 504) fail("sent and overrun against the blocks made", s.blocksOverrun + s.blocksSent);

    /* Two stalls: the flag goes with the block after each gap only (streamTxWrite checks that for every block). */
    reset(); streamStart(&s, false); run(4); room = 0; run(300); room = 1u << 20; run(100); room = 0; run(300); room = 1u << 20; run(100);

    /* A restart: the sequence begins again at 0, and the counters. */
    reset(); run(50); streamStart(&s, false); run(10); s.streaming = false; run(3); seen = 0; streamStart(&s, false); run(5);
    if (s.blocksSent < 3 || s.blocksSent > 6) fail("restart counters", s.blocksSent);
    if (lastSeq > 5) fail("restart sequence", lastSeq);

    /* A stray bit after an LSB is reported, and a clean block is not. */
    static uint8_t one[BLOCK_BYTES];
    static uint32_t words[2 * BLOCK_FRAMES];
    blockPack(one, 0, 0, words);
    if (one[10] & BLOCK_TAIL) fail("tail flag on a clean block", one[10]);
    words[101] = 0x40;
    blockPack(one, 0, 0, words);
    if (!(one[10] & BLOCK_TAIL)) fail("tail flag missing", one[10]);

    /* The pattern needs no ring contents, and every block says what it is. */
    reset(); streamStart(&s, true); run(200);
    if (!(flagsSeen & BLOCK_PATTERN) || delivered < 198) fail("pattern stream", delivered);

    dacTables();
    dacSwitch();

    printf(failures ? "hosttest: %d FAILED\n" : "hosttest: ring, overrun and block logic pass; the loopback's tables and switch pass\n", failures);
    return failures ? 1 : 0;
}
