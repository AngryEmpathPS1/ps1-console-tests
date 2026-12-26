/*
 * pico-audio/stream.h - THE RING'S BOOKKEEPING AND WHAT TO SEND NEXT (2026-10-30). Like block.h it has no Pico headers, as
 * pico-tas's padcore.c: hosttest.c runs this same code on the PC against a fake DMA and a fake USB, because it is the part of
 * the firmware with logic of its own, and the one a wrap-around bug would hide in.
 *
 * THE RING: 128 blocks, 262,144 bytes (the RP2350 has 520 KB), 743 ms of slack for the PC. The DMA fills it for ever on its own.
 * Nothing here can stop it: if the PC falls more than the ring behind, the blocks it missed are skipped and counted, the
 * sequence numbers jump, and the next block says the gap was the Pico's (BLOCK_OVERRUN).
 */
#ifndef PICO_AUDIO_STREAM_H
#define PICO_AUDIO_STREAM_H
#include <stdbool.h>
#include <stddef.h>
#include "block.h"

#define RING_BLOCKS  128
#define BLOCK_WORDS  (2 * BLOCK_FRAMES)
#define RING_WORDS   (RING_BLOCKS * BLOCK_WORDS)

typedef struct {
    uint64_t wordsDone;         /* words the DMA has taken since power-up */
    uint32_t lastIndex;
    bool streaming, pattern, gapPending;
    uint64_t nextBlock, baseBlock;
    uint32_t blocksSent, blocksOverrun;
} stream_t;

/* The USB side, from main.c (or hosttest.c). */
uint32_t streamTxRoom(void);
void streamTxWrite(const uint8_t *b, uint32_t n);

/* index = where the DMA has got to, in words. It holds the end address, RING_WORDS, for a moment before its control channel
 * resets it; the modulo reads that as word 0. Called far oftener than the 743 ms a lap takes, so a lap cannot be missed. */
static inline void streamPoll(stream_t *s, uint32_t index) {
    s->wordsDone += (index + RING_WORDS - s->lastIndex) % RING_WORDS;
    s->lastIndex = index;
}

/* Blocks finished. Two words held back: the address moves as a write is issued, and the word lands just after. */
static inline uint64_t streamBlocksDone(const stream_t *s) { return (s->wordsDone < 2 ? 0 : s->wordsDone - 2) / BLOCK_WORDS; }

/* The ring index of the newest whole frame, its left word: words alternate L, R from the very first, so even is left. */
static inline uint32_t streamLastFrame(const stream_t *s) {
    return (uint32_t)((s->wordsDone >= 4 ? (s->wordsDone - 4) & ~(uint64_t)1 : 0) % RING_WORDS);
}

static inline void streamStart(stream_t *s, bool test) {
    s->pattern = test;
    s->baseBlock = s->nextBlock = streamBlocksDone(s);   /* the block now filling: a word of it may predate the command, no matter */
    s->blocksSent = s->blocksOverrun = 0;
    s->gapPending = false;
    s->streaming = true;
}

/* One block a call, so the USB task keeps its turn. A block is read only while the DMA is at least one block short of coming
 * round to it again, and packing takes far less than the 5.8 ms that one block gives. */
static inline void streamPump(stream_t *s, const uint32_t *ring) {
    static uint8_t tx[BLOCK_BYTES];
    const uint64_t done = streamBlocksDone(s);
    if (s->nextBlock >= done) return;
    const uint64_t behind = done - s->nextBlock;
    if (behind > RING_BLOCKS - 2) {
        const uint32_t skip = (uint32_t)(behind - RING_BLOCKS / 2);
        s->nextBlock += skip; s->blocksOverrun += skip; s->gapPending = true;
    }
    if (streamTxRoom() < BLOCK_BYTES) return;
    const uint32_t *raw = s->pattern ? NULL : &ring[(uint32_t)(s->nextBlock % RING_BLOCKS) * BLOCK_WORDS];
    blockPack(tx, (uint32_t)(s->nextBlock - s->baseBlock), s->gapPending ? BLOCK_OVERRUN : 0, raw);
    s->gapPending = false;
    streamTxWrite(tx, BLOCK_BYTES);
    s->nextBlock++; s->blocksSent++;
}
#endif
