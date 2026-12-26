/*
 * pico-audio/block.h - ONE BLOCK OF THE USB STREAM (2026-10-30). Plain C with no Pico headers: tools/picoaudiobuild.js also
 * runs this same code on the PC (hosttest.c), and tools/audiocaptest.js feeds what it wrote to tools/audiocap.js, so the two
 * ends are checked against each other and not against a copy.
 *
 *    0   'P' 'S' 'X' 'B'
 *    4   u32 sequence: blocks since the start command, in the order they were CAPTURED. A gap is a loss.
 *    8   u16 frames in this block
 *   10   u8  flags, BLOCK_*
 *   11   u8  version
 *   12   u32 FNV-1a of bytes 0-11 and the payload
 *   16   payload: left then right, 3 bytes each, little-endian, as a 24-bit .wav holds them
 * All little-endian. A block is 1,552 bytes, 172.25 of them a second: 267,339 bytes/s.
 */
#ifndef PICO_AUDIO_BLOCK_H
#define PICO_AUDIO_BLOCK_H
#include <stdint.h>

#define BLOCK_FRAMES   256
#define BLOCK_HEADER   16
#define BLOCK_BYTES    (BLOCK_HEADER + BLOCK_FRAMES * 6)
#define BLOCK_VERSION  1

#define BLOCK_PATTERN  0x01   /* made up by the Pico, not the ADC: every sample is known, see blockPattern */
#define BLOCK_TAIL     0x02   /* a clock after an LSB read 1: figure 24 draws DOUT low there, so the words are misaligned */
#define BLOCK_OVERRUN  0x04   /* the gap before this block was the Pico's: the PC took too long and the ring lapped it */

static inline void blockPut32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static inline uint32_t blockFnv(uint32_t h, const uint8_t *p, uint32_t n) {
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

/* The sample the test stream holds at frame i of block seq, left channel; the right is its complement. */
static inline uint32_t blockPattern(uint32_t seq, uint32_t i) { return ((seq << 8) | i) & 0xFFFFFFu; }

/* Fills b (BLOCK_BYTES). raw = BLOCK_FRAMES pairs of PIO words, the sample in the top 24 bits; NULL = the test pattern. */
static inline void blockPack(uint8_t *b, uint32_t seq, uint8_t flags, const uint32_t *raw) {
    uint8_t *o = b + BLOCK_HEADER;
    uint32_t tail = 0;
    for (uint32_t i = 0; i < BLOCK_FRAMES; i++) {
        uint32_t l, r;
        if (raw) { l = raw[2 * i]; r = raw[2 * i + 1]; tail |= (l | r) & 0xFF; l >>= 8; r >>= 8; }
        else { l = blockPattern(seq, i); r = ~l & 0xFFFFFFu; flags |= BLOCK_PATTERN; }
        o[0] = (uint8_t)l; o[1] = (uint8_t)(l >> 8); o[2] = (uint8_t)(l >> 16);
        o[3] = (uint8_t)r; o[4] = (uint8_t)(r >> 8); o[5] = (uint8_t)(r >> 16);
        o += 6;
    }
    if (tail) flags |= BLOCK_TAIL;
    b[0] = 'P'; b[1] = 'S'; b[2] = 'X'; b[3] = 'B';
    blockPut32(b + 4, seq);
    b[8] = (uint8_t)BLOCK_FRAMES; b[9] = (uint8_t)(BLOCK_FRAMES >> 8);
    b[10] = flags; b[11] = BLOCK_VERSION;
    blockPut32(b + 12, blockFnv(blockFnv(2166136261u, b, 12), b + BLOCK_HEADER, BLOCK_BYTES - BLOCK_HEADER));
}
#endif
