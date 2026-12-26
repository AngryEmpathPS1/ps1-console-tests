/*
 * link.h - pico-serial's LINK MODE codec (2026-10-22): the one byte stream between the bridge and a page that runs an
 * emulated PlayStation on the other end of a link cable (our emulator holds the same table).
 *
 * WHY ONE STREAM. A link game changes the port's rate (Duke Nukem: Total Meltdown and Formula 1's race: ~9,800 ->
 * 2,116,800 baud) and its two output lines while it runs; a browser's Web Serial changes the rate only by closing the
 * port, and a USB control request for the lines is not ordered with the bytes around it. So the page opens the port at
 * LINK_BAUD (the bridge then speaks this) and sends everything in band, in order.
 *
 * WHY THE GAPS (version 2). USB carries events in packets, a millisecond apart: a console's line pulse - Duke's
 * handshake acknowledges every byte by taking DTR down and up again ~35 us later - arrives with its two edges in one
 * packet, and put into the other console at once the pulse is gone (tools/bridgelinktest.js: Duke never connected).
 * So each end says how long after the event before it each event happened (FE 04 / FE 13), and the other end keeps
 * the spacing: an event happens no sooner than the gap after the one before it, and no sooner than it arrives.
 *
 *   to the bridge:   any byte but FEh       data for the console
 *                    FE 00                  a data FEh
 *                    FE 01 r0 r1 r2 r3      the UART's rate (little-endian)
 *                    FE 02 f                format: bits 0-1 data bits - 5, bit 2 parity on, bit 3 odd, bit 4 two stop bits
 *                    FE 03 l                the console's inputs: bit 0 its CTS, bit 1 its DSR (1 = asserted)
 *                    FE 04 g0 g1            the next event comes g us after the one before it (65535: that or more)
 *                    FE 05 n                a ping: the bridge answers FE 14 n at once (the page times USB's round trip)
 *   from the bridge: any byte but FEh       data from the console
 *                    FE 00                  a data FEh
 *                    FE 10 l                the console's outputs changed: bit 0 its RTS, bit 1 its DTR
 *                    FE 11 b e              a byte with errors: e bit 0 framing, bit 1 parity, bit 2 overrun
 *                    FE 12 v                link mode entered, codec version v
 *                    FE 13 g0 g1            the next event came g us after the one before it (65535: that or more)
 *                    FE 14 n                the answer to FE 05 n
 * A data byte's moment is when its stop bit ends; back-to-back bytes carry no gap (their framing spaces them).
 * No SDK here: tools/bridgelinktest.js --c builds it on the host against the JS.
 */
#ifndef PSX_LINK_H
#define PSX_LINK_H
#include <stdint.h>

#define LINK_BAUD     1234567u
#define LINK_ESC      0xFE
#define LINK_VERSION  2
#define LINK_GAP_MAX  65535u

enum { LINK_NONE, LINK_DATA, LINK_RATE, LINK_FORMAT, LINK_LINES, LINK_GAP, LINK_PING };

typedef struct { uint8_t esc, n, buf[5]; } link_parser;

/* One byte from the page. Returns what it completed (LINK_NONE while an escape is still arriving) and its value. */
static inline int link_feed(link_parser *p, uint8_t c, uint32_t *val) {
    if (!p->esc) {
        if (c != LINK_ESC) { *val = c; return LINK_DATA; }
        p->esc = 1; p->n = 0;
        return LINK_NONE;
    }
    p->buf[p->n++] = c;
    const uint8_t k = p->buf[0];
    const uint8_t want = k == 0 ? 0 : k == 1 ? 4 : (k == 2 || k == 3 || k == 5) ? 1 : k == 4 ? 2 : 0xFF;
    if (want == 0xFF) { p->esc = 0; return LINK_NONE; }          /* an unknown escape: dropped */
    if (p->n - 1 < want) return LINK_NONE;
    p->esc = 0;
    switch (k) {
        case 0: *val = LINK_ESC; return LINK_DATA;
        case 1: *val = (uint32_t)p->buf[1] | ((uint32_t)p->buf[2] << 8) | ((uint32_t)p->buf[3] << 16) | ((uint32_t)p->buf[4] << 24); return LINK_RATE;
        case 2: *val = p->buf[1]; return LINK_FORMAT;
        case 3: *val = p->buf[1]; return LINK_LINES;
        case 5: *val = p->buf[1]; return LINK_PING;
        default: *val = (uint32_t)p->buf[1] | ((uint32_t)p->buf[2] << 8); return LINK_GAP;
    }
}

/* A byte from the console for the page: plain, escaped, or with its errors. Returns the bytes written to out (<= 4). */
static inline int link_byte(uint8_t c, uint8_t errors, uint8_t *out) {
    if (errors) { out[0] = LINK_ESC; out[1] = 0x11; out[2] = c; out[3] = errors; return 4; }
    if (c == LINK_ESC) { out[0] = LINK_ESC; out[1] = 0; return 2; }
    out[0] = c; return 1;
}
static inline int link_lines(uint8_t v, uint8_t *out) { out[0] = LINK_ESC; out[1] = 0x10; out[2] = v; return 3; }
static inline int link_hello(uint8_t *out) { out[0] = LINK_ESC; out[1] = 0x12; out[2] = LINK_VERSION; return 3; }
static inline int link_pong(uint8_t n, uint8_t *out) { out[0] = LINK_ESC; out[1] = 0x14; out[2] = n; return 3; }
static inline int link_gap(uint32_t us, uint8_t *out) {
    if (us > LINK_GAP_MAX) us = LINK_GAP_MAX;
    out[0] = LINK_ESC; out[1] = 0x13; out[2] = (uint8_t)us; out[3] = (uint8_t)(us >> 8); return 4;
}

#endif
