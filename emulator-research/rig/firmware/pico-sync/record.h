/*
 * pico-sync/record.h - WHAT AN EDGE BECOMES (2026-11-08). No Pico headers, as pico-audio's stream.h: hosttest.c runs this same
 * code on the PC, because it is the part with logic of its own - a pulse shorter than the interrupt's latency, the ring filling.
 *
 * A RECORD is 8 bytes, little-endian: A5h, its type, a 32-bit microsecond stamp (time_us_32: wraps every 71.6 minutes - the PC
 * unwraps it, a stamp is never older than the one before), then two bytes:
 *   type 1 EDGE:  the input (0-7 VSync 1-8, 8-15 flash 1-8, 16 SYNC), its new level (bit 0) | 2 if this is the first half of a
 *                 pulse the interrupt came too late to see (the line went and came back: its flip first, then where it is)
 *   type 2 START: the stamp, then nothing - the next record (type 4) holds the levels
 *   type 3 LOST:  records the ring had no room for since the last one: the count in the stamp's place
 *   type 4 LEVELS: the 17 inputs' levels as they stand, bits 0-16, in the stamp's place; the threshold's duty (0-255) in byte 6
 *   type 5 HIGH:  the clock's upper 32 bits (time_us_64 >> 32) in the stamp's place, at START and whenever they change
 */
#ifndef PICO_SYNC_RECORD_H
#define PICO_SYNC_RECORD_H
#include <stdbool.h>
#include <stdint.h>

#define SYNC_INPUTS 17
#define REC_RING    4096            /* 32 KB: at 8 consoles' VSync (960 edges a second) over 4 s of a stalled PC */
#define EDGE_RISE   0x8u            /* the RP2040 / RP2350 GPIO interrupt's event bits (GPIO_IRQ_EDGE_RISE / _FALL) */
#define EDGE_FALL   0x4u

typedef struct {
    uint8_t ring[REC_RING][8];
    volatile uint32_t head, tail;
    uint32_t lost;                  /* records dropped since the last LOST record */
    uint32_t known;                 /* the levels last recorded, bits 0-16 */
    uint32_t edges;                 /* edges recorded since START */
} recs_t;

static inline void recPut(recs_t *r, uint8_t type, uint32_t v, uint8_t a, uint8_t b) {
    if (r->head - r->tail >= REC_RING) { r->lost++; return; }
    uint8_t *x = r->ring[r->head % REC_RING];
    x[0] = 0xA5; x[1] = type; x[2] = (uint8_t)v; x[3] = (uint8_t)(v >> 8); x[4] = (uint8_t)(v >> 16); x[5] = (uint8_t)(v >> 24); x[6] = a; x[7] = b;
    r->head++;
}

/* One input's interrupt: its latched events and its level now. A record for every change the latch shows. */
static inline void recEdge(recs_t *r, uint32_t ts, unsigned input, uint32_t events, bool level) {
    const bool was = (r->known >> input) & 1;
    if ((events & (EDGE_RISE | EDGE_FALL)) == (EDGE_RISE | EDGE_FALL) && level == was) {
        recPut(r, 1, ts, (uint8_t)input, (uint8_t)((level ? 0u : 1u) | 2u));   /* there and back inside the latency */
        recPut(r, 1, ts, (uint8_t)input, (uint8_t)level);
        r->edges += 2;
    } else if (level != was || events) {
        recPut(r, 1, ts, (uint8_t)input, (uint8_t)level);
        r->edges++;
    }
    r->known = (r->known & ~(1u << input)) | ((uint32_t)level << input);
}

/* Recording starts: the clock's high word, the stamp, the levels as they stand. */
static inline void recStart(recs_t *r, uint64_t now, uint32_t levels, uint8_t duty) {
    r->head = r->tail = 0; r->lost = 0; r->edges = 0;
    r->known = levels;
    recPut(r, 5, (uint32_t)(now >> 32), 0, 0);
    recPut(r, 2, (uint32_t)now, 0, 0);
    recPut(r, 4, levels, duty, 0);
}

/* The main loop's side: a LOST record once there is room for it. */
static inline void recFlushLost(recs_t *r) {
    if (r->lost && r->head - r->tail < REC_RING) { const uint32_t n = r->lost; r->lost = 0; recPut(r, 3, n, 0, 0); }
}
#endif
