/*
 * pico-sync/hosttest.c - record.h on the PC (built and run by tools/picosyncbuild.js, which stops on a failure): the edge cases
 * of an edge - a plain change, a pulse inside the interrupt's latency, a latch with no change, the ring full and the LOST record
 * that follows, START's three records.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "record.h"

static recs_t r;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static const uint8_t *rec(uint32_t i) { return r.ring[i % REC_RING]; }
static uint32_t u32(const uint8_t *x) { return x[2] | (x[3] << 8) | (x[4] << 16) | ((uint32_t)x[5] << 24); }

int main(void) {
    /* START: HIGH, START, LEVELS */
    recStart(&r, 0x0000000512345678ull, 0x10003, 96);
    CHECK(r.head == 3, "start writes 3 records, wrote %u", r.head);
    CHECK(rec(0)[0] == 0xA5 && rec(0)[1] == 5 && u32(rec(0)) == 5, "HIGH");
    CHECK(rec(1)[1] == 2 && u32(rec(1)) == 0x12345678, "START stamp");
    CHECK(rec(2)[1] == 4 && u32(rec(2)) == 0x10003 && rec(2)[6] == 96, "LEVELS");

    /* a plain fall on input 0 (known high) */
    recEdge(&r, 1000, 0, EDGE_FALL, false);
    CHECK(r.head == 4 && rec(3)[1] == 1 && rec(3)[6] == 0 && rec(3)[7] == 0 && u32(rec(3)) == 1000, "plain fall");
    CHECK(((r.known >> 0) & 1) == 0, "known follows");

    /* a pulse inside the latency on input 2 (known low): both edges latched, level low again */
    recEdge(&r, 2000, 2, EDGE_RISE | EDGE_FALL, false);
    CHECK(r.head == 6, "pulse writes two records, head %u", r.head);
    CHECK(rec(4)[6] == 2 && rec(4)[7] == (1 | 2), "pulse's first half: high, flagged");
    CHECK(rec(5)[6] == 2 && rec(5)[7] == 0, "pulse's second half: low");

    /* both edges latched but the level changed (high now): one record */
    recEdge(&r, 3000, 3, EDGE_RISE | EDGE_FALL, true);
    CHECK(r.head == 7 && rec(6)[7] == 1, "two edges, a change: one record");

    /* the SYNC input (16) rises */
    recEdge(&r, 4000, 16, EDGE_RISE, true);
    CHECK(r.head == 8 && rec(7)[6] == 16 && ((r.known >> 16) & 1), "SYNC");
    CHECK(r.edges == 5, "edges counted 5, got %u", r.edges);

    /* fill the ring: the overflow is counted, then reported once there is room */
    while (r.head - r.tail < REC_RING) recEdge(&r, 5000, 1, EDGE_RISE, true);
    const uint32_t full = r.head;
    recEdge(&r, 6000, 1, EDGE_FALL, false);
    recEdge(&r, 6001, 1, EDGE_RISE, true);
    CHECK(r.head == full && r.lost == 2, "full ring: nothing written, 2 lost (lost %u)", r.lost);
    recFlushLost(&r);
    CHECK(r.lost == 2, "no room yet: the LOST record waits");
    r.tail += 10;
    recFlushLost(&r);
    CHECK(r.lost == 0 && rec(r.head - 1)[1] == 3 && u32(rec(r.head - 1)) == 2, "LOST record with the count");

    if (fails) { printf("hosttest: %d failed\n", fails); return 1; }
    printf("hosttest: record logic passes\n");
    return 0;
}
