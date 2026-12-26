/*
 * pico-audio/dac.h - THE LOOPBACK'S TEST SIGNALS: WHAT THE PCM5102A PLAYS (2026-11-10). Plain C with no Pico headers, as
 * block.h: hosttest.c runs this same code on the PC and writes its tables to pico-audio/build/dac_tables.dat, and
 * tools/audiocaptest.js holds them against tools/audiocap.js's own reckoning of the same signals, so the end that plays and the
 * end that measures are checked against each other and not against a copy.
 *
 * A TABLE is one period of a signal, DAC_FRAMES stereo frames, L then R, played round and round by DMA (main.c, THE LOOPBACK).
 * Every tone in it is on a bin: k whole cycles in the table, so a capture of any whole number of tables holds no leakage and
 * its periods can be averaged sample for sample - the DAC and the ADC run on one clock, so a table is the same N frames long at
 * both ends, for ever.
 *
 * THE CAP. No sample of any table goes past DAC_CAP, -6.02 dBFS, whatever level is asked for. The PCM5102A's full scale is
 * 2.1 V RMS (SLAS859C, Electrical Characteristics), 2.97 V peak; through 33K into the PCM1808's 60K (SLES177B 6.5, typical)
 * that is 1.92 V peak, over the ADC's 1.5 V (0.6 x VCC peak to peak at 5 V); without the resistors, 2.97 V on a 2.5 V centre
 * swings the input to -0.47 V, past the 0.3 V the chip takes beyond its supply. At the cap the ADC sees -3.9 dBFS.
 */
#ifndef PICO_AUDIO_DAC_H
#define PICO_AUDIO_DAC_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#define DAC_FRAMES   8192                 /* 185.8 ms at 44,097.22 Hz; a bin is fs / 8192 = 5.383 Hz */
#define DAC_WORDS    (2 * DAC_FRAMES)
#define DAC_CAP      (1 << 30)            /* -6.02 dBFS of a 32-bit word */
#define DAC_LEVEL_MIN      6              /* dB under full scale: asking for less gets this */
#define DAC_LEVEL_MAX      140
#define DAC_LEVEL_DEFAULT  10
#define DAC_TONE_L   185                  /* 995.85 Hz, left */
#define DAC_TONE_R   233                  /* 1254.23 Hz, right: no harmonic of either lands on the other below fs/2 */
#define DAC_MULTI    31

/* The signals, by the command that asks for each (main.c). */
#define DAC_ZERO     'Z'   /* zeros: the DAC's zero-data detect mutes its output after 1024 frames (SLAS859C 9.3.2.3) */
#define DAC_TONE     'T'   /* DAC_TONE_L on the left and DAC_TONE_R on the right, each at the level */
#define DAC_MULTI_L  'M'   /* the 31 tones on the left only, each at the level less 20 log10(31) = 29.8 dB; the right zero */
#define DAC_MULTI_R  'm'   /* the same on the right only */

/* The ISO third-octave centres from 20 Hz to 20 kHz, each at its nearest bin (21.5, 26.9, 32.3 ... 15,998, 19,998 Hz). */
static const uint16_t dacMultiBins[DAC_MULTI] = {
    4, 5, 6, 7, 9, 12, 15, 19, 23, 30, 37, 46, 59, 74, 93, 117, 149, 186, 232, 297, 372, 464, 585, 743, 929, 1170, 1486, 1858,
    2322, 2972, 3715 };
/* Tone i starts at table offset floor(i(i+1)/2 x N / 31): Schroeder's phases, so the 31 do not all peak together. The level
 * never depends on them - each tone is a 31st of the whole, so no sum can pass it - only how loud the mixture sounds. */
static inline uint32_t dacMultiPhase(uint32_t i) { return (uint32_t)((uint64_t)(i * (i + 1) / 2) * DAC_FRAMES / DAC_MULTI % DAC_FRAMES); }

/* sin(2 pi i / N) x (2^31 - 1), rounded: every bin-centred tone's samples are entries of this, sample n of bin k being
 * dacSin[k n mod N], so the tables are exact lookups and the same on any machine to the rounding of sin(). */
static int32_t dacSin[DAC_FRAMES];
static inline void dacInit(void) {
    for (uint32_t i = 0; i < DAC_FRAMES; i++) dacSin[i] = (int32_t)lround(2147483647.0 * sin(6.283185307179586 * i / DAC_FRAMES));
}

/* The amplitude of a level, as a fraction of 2^31; held at the cap. */
static inline uint32_t dacAmp(int level) {
    if (level < DAC_LEVEL_MIN) level = DAC_LEVEL_MIN;
    if (level > DAC_LEVEL_MAX) level = DAC_LEVEL_MAX;
    const double a = 2147483648.0 * pow(10.0, -level / 20.0);
    return a >= DAC_CAP ? DAC_CAP : (uint32_t)llround(a);
}
static inline int32_t dacClamp(int64_t v) { return v > DAC_CAP ? DAC_CAP : v < -DAC_CAP ? -DAC_CAP : (int32_t)v; }
/* sum / 2^31, rounded half up */
static inline int32_t dacScale(int64_t sum) { return dacClamp((sum + (1LL << 30)) >> 31); }

/* Fills t (DAC_WORDS) with one period of sig at level. */
static inline void dacFill(int32_t *t, uint8_t sig, int level) {
    const int64_t a = dacAmp(level), at = a / DAC_MULTI;
    for (uint32_t n = 0; n < DAC_FRAMES; n++) {
        int64_t l = 0, r = 0;
        if (sig == DAC_TONE) {
            l = dacSin[(DAC_TONE_L * n) % DAC_FRAMES] * a;
            r = dacSin[(DAC_TONE_R * n) % DAC_FRAMES] * a;
        } else if (sig == DAC_MULTI_L || sig == DAC_MULTI_R) {
            int64_t s = 0;
            for (uint32_t i = 0; i < DAC_MULTI; i++) s += dacSin[(dacMultiBins[i] * n + dacMultiPhase(i)) % DAC_FRAMES] * at;
            if (sig == DAC_MULTI_L) l = s; else r = s;
        }
        t[2 * n] = dacScale(l);
        t[2 * n + 1] = dacScale(r);
    }
}

/* THE SWITCH. Two tables: the DMA plays one, round and round, while the other waits. The DMA's control channel reloads from
 * `next` at each table's end, so a new signal is written into the idle table and `next` pointed at it; it starts at the next
 * table boundary - a frame boundary, and a multiple of N frames since power-up. A table the DMA might still read is never
 * written: the idle one is filled only once the DMA is inside the table `next` names. */
typedef struct {
    int32_t *buf[2];
    int32_t *volatile next;       /* the control channel's source */
    uint8_t sig[2], lev[2];       /* what each table holds */
    uint8_t level;                /* the level the next signal is made at ('v') */
    uint8_t want, wantLevel;      /* a signal asked for and not yet written, or 0 */
    uint32_t fills;
} dac_t;

static inline void dacStart(dac_t *d, int32_t *a, int32_t *b) {
    d->buf[0] = a; d->buf[1] = b; d->next = a;
    d->sig[0] = d->sig[1] = DAC_ZERO; d->lev[0] = d->lev[1] = DAC_LEVEL_DEFAULT;
    d->level = DAC_LEVEL_DEFAULT; d->want = 0; d->fills = 0;
}
/* Which table holds the DMA's read address. A table's end counts as inside it - the moment before the control channel moves the
 * DMA on - but only where it is not the other table's start: main.c's two tables lie end to start, and there the address is
 * taken as the start of the later one. Both readings of that address are safe (dacService): taken as the later table, the
 * idle one is written only if `next` names the later table, and then the DMA is leaving the earlier one either way. (Read end
 * first, as this was written at first, hosttest.c's fake DMA saw a table rewritten the moment it finished it, 2026-11-10: harmless
 * only because the control channel moves on within cycles and a fill takes milliseconds. Start first needs no such argument.) */
static inline int dacReading(const dac_t *d, uintptr_t addr) {
    const uintptr_t size = DAC_WORDS * sizeof(int32_t);
    for (int b = 0; b < 2; b++) { const uintptr_t s = (uintptr_t)d->buf[b]; if (addr >= s && addr < s + size) return b; }
    for (int b = 0; b < 2; b++) if (addr == (uintptr_t)d->buf[b] + size) return b;
    return -1;
}
static inline void dacSetLevel(dac_t *d, int level) {
    d->level = (uint8_t)(level < DAC_LEVEL_MIN ? DAC_LEVEL_MIN : level > DAC_LEVEL_MAX ? DAC_LEVEL_MAX : level);
}
static inline void dacRequest(dac_t *d, uint8_t sig) { d->want = sig; d->wantLevel = d->level; }
/* Call often. reading = dacReading() of the DMA's read address now. True when it wrote a table. */
static inline bool dacService(dac_t *d, int reading) {
    if (!d->want || reading < 0 || d->buf[reading] != d->next) return false;
    const int idle = 1 - reading;
    dacFill(d->buf[idle], d->want, d->wantLevel);
    d->sig[idle] = d->want; d->lev[idle] = d->wantLevel;
    d->next = d->buf[idle];
    d->want = 0; d->fills++;
    return true;
}
#endif
