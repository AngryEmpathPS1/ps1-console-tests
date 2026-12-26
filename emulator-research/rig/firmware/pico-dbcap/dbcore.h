/* pico-dbcap/dbcore.h - THE RECEIVER'S CORE (cart ROM v4, 2026-11-17): what a Pico does with the bytes the cart ROM writes to
 * the GameShark's DB-25 comms port. Pure C, no hardware: main.c (the Pico's pins, the PIO program, USB) and tools/dbcaptest.js (this same C as
 * WebAssembly, driven by our emulator model through a cart ROM in the emulator) both call exactly these. */
#ifndef DBCORE_H
#define DBCORE_H
#include <stdint.h>

#define DB_TXQ 65536u                      /* bytes queued for the console (an upload streams through it) */
#define DB_RING 16384u                    /* bytes buffered between the pins and the USB: the cart sends ~330 KB/s at most, USB takes >1 MB/s */

enum { DB_STAT_BYTES, DB_STAT_OVERFLOW, DB_STAT_FRAMES, DB_STAT_OK, DB_STAT_BAD, DB_STAT_HELD, DB_STAT_LASTSTAGE, DB_STAT_FILL, DB_STAT_DIFF, DB_STAT_N };

/* mode 0: STB held high while there is room (it drops, so the console waits, when the ring is 3/4 full); mode 1: STB drops after every
 * ACK and comes back when the glue calls dbcap_rearm() (a few microseconds on), in case the cart latches STB per byte */
void dbcap_init(uint32_t mode, uint32_t sample);
uint32_t dbcap_stb(void);                 /* the level to drive on the DB-25's STB pin (pin 10) */
void dbcap_ack(uint32_t s0, uint32_t s1); /* an ACK pulse (pin 11) was seen: the data lines at its edge (s0) and a few cycles later (s1) */
void dbcap_rearm(void);                   /* mode 1: raise STB again */
uint32_t dbcap_pop(uint8_t *dst, uint32_t max);   /* bytes received, in order; returns how many */
/* THE EXTERNAL CLOCK (v5, 2026-11-17): the PIO variant (pico-dbcap/main_ts.c, dbcap_ts) hands each ACK's TIMESTAMP too - a down-counter that ran
 * between the ACKs, in units of dbcap_set_clock's unit_ps picoseconds. A byte that arrives BETWEEN frames and is 0A0h-0DFh is a MARK (tools/cartmode.js's CLOCK mode,
 * a test's own write of one byte to 1F060008h before or after an operation): the core writes a text line (MARK, the tag in hex, the ns since the first ACK with three decimals) into the stream
 * right behind the byte, so a frame is never cut. tools/dbmarks.js reads the lines. */
void dbcap_set_clock(uint32_t unit_ps, uint32_t overhead_units);   /* a count unit's length in ps; the units the PIO program does not count between two ACKs (added to every delta) */
void dbcap_ack_ts(uint32_t s0, uint32_t s1, uint32_t ts);          /* dbcap_ack with the timestamp */
/* THE PC -> CONSOLE PATH (v5; wanted here: the boot mode, an uploaded program, a running test's inputs). The console ASKS: AFh, n low, n high, written the usual way between frames; the core
 * answers by starting a FEED of n bytes from the queue (dbcap_txq_push). The glue (main_ts.c, or a test's adapter) walks the states: 1 ANNOUNCE - hold STB low for >= 20 us (the console is
 * waiting for STB to fall: "I heard"), then dbcap_feed_present(); 2 PRESENTED - drive dbcap_data() on GP0-GP7 and STB high, wait for the console's ACK, drop STB and let go of the lines at once,
 * dbcap_feed_done(); 3 WANT-NEXT / STALLED - the queue is empty (or the next byte is not asked for yet): STB low, call dbcap_feed_present() again, and dbcap_feed_abort() after a timeout;
 * 0 - the request is answered: STB is dbcap_stb()'s again. The console's ACKs during a feed are not part of the stream (their words come through the PIO FIFO a little later:
 * dbcap_feed_done counts them to be dropped). dbcap_init leaves the queue alone. */
uint32_t dbcap_txq_push(const uint8_t *p, uint32_t n);   /* returns how many fitted */
uint32_t dbcap_txq_space(void);
uint32_t dbcap_txq_fill(void);
void dbcap_txq_clear(void);
uint32_t dbcap_feed_state(void);
uint32_t dbcap_feed_present(void);        /* 1: a byte is now to be driven (state 2) */
uint32_t dbcap_data(void);
void dbcap_feed_done(void);
void dbcap_feed_abort(void);
/* THE PROBES (v5): GP11-GP22, sampled with every ACK (the PIO program pushes the whole pin state behind the count); with dbcap_set_probe(1) each MARK line ends with p=<12 bits hex> */
void dbcap_set_probe(uint32_t on);
/* LISTEN-ONLY (2026-11-17): a console's REQUEST (AFh, n, n) is parsed as the stream byte it is and NEVER starts a feed, so STB is not taken low
 * for it and nothing waits for a glue that does not exist (main.c, which has no feed code; a firmware that did would hold STB low for ever and the cart would drop the DB-25). Set once after dbcap_init;
 * it survives later dbcap_init calls. Without it the plain listener (main.c) wedged STB low at the first v5 cart boot's request. */
void dbcap_set_listen_only(uint32_t on);
void dbcap_ack_ts3(uint32_t s0, uint32_t s1, uint32_t ts, uint32_t pins);
uint32_t dbcap_stat(uint32_t i);          /* the counters above: bytes, ring overflows, frames seen, frames whose byte sum was good / bad, STB held low, the last frame's stage, ring fill, ACKs whose two samples differed */
#endif
