/* pico-dbcap/dbcore.c - see dbcore.h. The stream parser reads the cart's frames as tools/cartsnap.js does ("AESNAP01", records of tag / width /
 * count / address / values, tag FFh, a byte sum, "\nENDSNAP\n") only to COUNT them and check each one's sum: the bytes themselves go out
 * unchanged, in order, whole - bytes between frames (the cold block's zero padding, the DB-25 mirror of a half-sent frame) are passed too. */
#include "dbcore.h"

static struct {
    uint8_t buf[DB_RING];
    uint32_t head, tail, mode, sample, stb, stat[DB_STAT_N];
    /* the frame parser */
    uint32_t st, n, sum, w, cnt, left, stage, want;
    uint8_t hdr[8];
    uint32_t unit_ps, overhead, have, last;
    uint64_t t_units;
    uint32_t skip_acks, rq_st, rq_n, feed, feed_left, feed_cur, probe_on, probes, listen_only;   /* the console-initiated PC->console path (v5): see dbcore.h */
} S;
/* the bytes queued for the console: not cleared by dbcap_init (a mode or sample command must not lose an upload in flight) */
static struct { uint8_t q[DB_TXQ]; uint32_t h, t; } T;

static const char MAGIC[8] = { 'A', 'E', 'S', 'N', 'A', 'P', '0', '1' };
static const char END[9] = { '\n', 'E', 'N', 'D', 'S', 'N', 'A', 'P', '\n' };
enum { P_MAGIC, P_TAG, P_HDR, P_DATA, P_SUM, P_END };

void dbcap_init(uint32_t mode, uint32_t sample) {
    const uint32_t u = S.unit_ps, o = S.overhead, po = S.probe_on, lo = S.listen_only;   /* the clock's calibration, the probe switch and listen-only outlive a mode or sample command */
    for (uint32_t i = 0; i < sizeof S; i++) ((volatile uint8_t *)&S)[i] = 0;
    S.unit_ps = u; S.overhead = o; S.probe_on = po; S.listen_only = lo;
    S.mode = mode; S.sample = sample; S.stb = 1;
}
static uint32_t fill(void) { return (S.head - S.tail) & (DB_RING - 1); }
uint32_t dbcap_stb(void) {
    if (S.feed) return 0;                  /* a request is being answered: the glue drives STB itself, state by state */
    if (S.mode == 0 && fill() > DB_RING * 3 / 4) { S.stat[DB_STAT_HELD]++; return 0; }
    return S.stb;
}
void dbcap_rearm(void) { S.stb = 1; }

/* one received byte through the frame parser */
static void feed(uint32_t b) {
    switch (S.st) {
    case P_MAGIC:
        if (b == (uint8_t)MAGIC[S.n]) { if (++S.n == 8) { S.st = P_TAG; S.sum = 0; S.n = 0; } }
        else S.n = (b == 'A') ? 1 : 0;
        break;
    case P_TAG:
        S.sum += b;
        if (b == 0xFF) { S.st = P_SUM; S.n = 0; S.w = 0; }
        else { S.hdr[0] = (uint8_t)b; S.n = 1; S.st = P_HDR; }
        break;
    case P_HDR:
        S.sum += b; S.hdr[S.n++] = (uint8_t)b;
        if (S.n == 8) {
            const uint32_t width = S.hdr[1], count = S.hdr[2] | ((uint32_t)S.hdr[3] << 8);
            if ((width != 1 && width != 2 && width != 4) || count > 4096) { S.st = P_MAGIC; S.n = 0; S.stat[DB_STAT_FRAMES]++; S.stat[DB_STAT_BAD]++; break; }
            S.left = width * count;
            S.want = (S.hdr[0] == 0x0F && width == 4 && count >= 1) ? 1 : 0;   /* the STAGE record: its first word */
            S.cnt = 0; S.stage = 0;
            S.st = S.left ? P_DATA : P_TAG;
        }
        break;
    case P_DATA:
        S.sum += b;
        if (S.want && S.cnt < 4) S.stage |= b << (8 * S.cnt);
        S.cnt++;
        if (--S.left == 0) { if (S.want) S.stat[DB_STAT_LASTSTAGE] = S.stage & 0xFF; S.st = P_TAG; }
        break;
    case P_SUM:
        S.w |= (uint32_t)b << (8 * S.n);
        if (++S.n == 4) { S.st = P_END; S.n = 0; S.cnt = (S.w == S.sum) ? 1 : 0; }
        break;
    case P_END:
        if (b == (uint8_t)END[S.n]) {
            if (++S.n == 9) { S.stat[DB_STAT_FRAMES]++; S.stat[S.cnt ? DB_STAT_OK : DB_STAT_BAD]++; S.st = P_MAGIC; S.n = 0; }
        } else { S.stat[DB_STAT_FRAMES]++; S.stat[DB_STAT_BAD]++; S.st = P_MAGIC; S.n = 0; }
        break;
    }
}

static void put_char(char c) { if (fill() < DB_RING - 1) { S.buf[S.head] = (uint8_t)c; S.head = (S.head + 1) & (DB_RING - 1); } }
static void put_dec(uint64_t v, uint32_t pad) {
    char t[24]; uint32_t n = 0;
    do { t[n++] = (char)('0' + (uint32_t)(v % 10)); v /= 10; } while (v || n < pad);
    while (n) put_char(t[--n]);
}
void dbcap_set_clock(uint32_t unit_ps, uint32_t overhead_units) { S.unit_ps = unit_ps; S.overhead = overhead_units; S.have = 0; S.t_units = 0; }

/* one ACK, whole: the frame parser, the REQUEST parser (AFh, n low, n high - between frames - starts a feed of n bytes), and, with a clock, the MARK line */
static void ack_core(uint32_t s0, uint32_t s1, int clocked) {
    if (S.skip_acks) { S.skip_acks--; return; }   /* the ACK of a byte the console took from the PC: not part of the stream */
    const uint32_t b = (S.sample ? s1 : s0) & 0xFF;
    if ((s0 & 0xFF) != (s1 & 0xFF)) S.stat[DB_STAT_DIFF]++;
    S.stat[DB_STAT_BYTES]++;
    const int between = S.st == P_MAGIC && S.n == 0;   /* outside any frame, and not the start of one */
    int req = 0;
    if (S.rq_st == 1) { S.rq_n = b; S.rq_st = 2; req = 1; }
    else if (S.rq_st == 2) { S.rq_n |= b << 8; S.rq_st = 0; req = 1; if (S.rq_n && !S.listen_only) { S.feed = 1; S.feed_left = S.rq_n; } }   /* listen-only: the request is a stream byte and nothing more - STB is never taken low for it */
    else if (between && b == 0xAF) { S.rq_st = 1; req = 1; }
    if (fill() >= DB_RING - 1) { S.stat[DB_STAT_OVERFLOW]++; return; }
    S.buf[S.head] = (uint8_t)b; S.head = (S.head + 1) & (DB_RING - 1);
    feed(b);
    if (S.mode == 1) S.stb = 0;
    if (clocked && between && !req && b >= 0xA0 && b <= 0xDF) {
        const uint64_t ps = S.t_units * (uint64_t)S.unit_ps;
        const uint64_t ns = ps / 1000u; const uint32_t frac = (uint32_t)(ps % 1000u);
        const char *hex = "0123456789abcdef";
        put_char('\n'); put_char('M'); put_char('A'); put_char('R'); put_char('K'); put_char(' ');
        put_char(hex[(b >> 4) & 15]); put_char(hex[b & 15]); put_char(' ');
        put_dec(ns, 1); put_char('.'); put_dec(frac, 3);
        if (S.probe_on) { put_char(' '); put_char('p'); put_char('='); put_char(hex[(S.probes >> 8) & 15]); put_char(hex[(S.probes >> 4) & 15]); put_char(hex[S.probes & 15]); }
        put_char('\n');
    }
}
void dbcap_ack(uint32_t s0, uint32_t s1) { ack_core(s0, s1, 0); }
void dbcap_ack_ts(uint32_t s0, uint32_t s1, uint32_t ts) {
    /* the count runs DOWN: the elapsed units since the last ACK are last - ts (mod 2^32), plus the units the PIO program spends not counting */
    if (S.have) S.t_units += (uint64_t)((S.last - ts) + S.overhead); else S.have = 1;
    S.last = ts;
    ack_core(s0, s1, 1);
}
void dbcap_set_probe(uint32_t on) { S.probe_on = on; }
void dbcap_set_listen_only(uint32_t on) { S.listen_only = on; }
void dbcap_ack_ts3(uint32_t s0, uint32_t s1, uint32_t ts, uint32_t pins) { S.probes = (pins >> 11) & 0xFFF; dbcap_ack_ts(s0, s1, ts); }

/* ---- the PC -> console path: the console ASKS (a request), the Pico answers byte by byte ---- */
uint32_t dbcap_txq_push(const uint8_t *p, uint32_t n) {
    uint32_t k = 0;
    while (k < n && ((T.h + 1) & (DB_TXQ - 1)) != T.t) { T.q[T.h] = p[k++]; T.h = (T.h + 1) & (DB_TXQ - 1); }
    return k;
}
uint32_t dbcap_txq_space(void) { return (T.t - T.h - 1) & (DB_TXQ - 1); }
uint32_t dbcap_txq_fill(void) { return (T.h - T.t) & (DB_TXQ - 1); }
void dbcap_txq_clear(void) { T.h = T.t = 0; }
uint32_t dbcap_feed_state(void) { return S.feed; }
uint32_t dbcap_feed_present(void) {
    if (S.feed == 2) return 1;
    if (!S.feed) return 0;
    if (T.h == T.t) { S.feed = 3; return 0; }   /* nothing queued: stalled, STB low, until the host sends more (or the glue gives up) */
    S.feed_cur = T.q[T.t]; T.t = (T.t + 1) & (DB_TXQ - 1); S.feed = 2;
    return 1;
}
uint32_t dbcap_data(void) { return S.feed_cur & 0xFF; }
void dbcap_feed_done(void) {
    if (S.feed != 2) return;
    S.skip_acks++;                                  /* the console's ACK of this byte is on its way through the PIO FIFO */
    if (S.feed_left) S.feed_left--;
    S.feed = S.feed_left ? 3 : 0;
}
void dbcap_feed_abort(void) { S.feed = 0; S.feed_left = 0; S.rq_st = 0; }
uint32_t dbcap_pop(uint8_t *dst, uint32_t max) {
    uint32_t n = 0;
    while (n < max && S.tail != S.head) { dst[n++] = S.buf[S.tail]; S.tail = (S.tail + 1) & (DB_RING - 1); }
    return n;
}
uint32_t dbcap_stat(uint32_t i) { return i == DB_STAT_FILL ? fill() : i < DB_STAT_N ? S.stat[i] : 0; }
