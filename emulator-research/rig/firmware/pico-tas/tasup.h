/*
 * pico-tas/tasup.h - A MOVIE SENT OVER THE NETWORK (2026-11-06; the Pico 2 W's player, tasnet.c). The upload's own logic, with no
 * Pico SDK in it, so tools/picotest.js runs this same C (as WebAssembly) against every way an upload can arrive or go wrong.
 *
 * THE UPLOAD (TCP 3340, tools/picotasup.js): "PTAS", the image's size (u32, little-endian), its CRC-32 (u32), then the image -
 * the bytes tools/picomovie.js puts at flash 40000h (MOVIE_OFFSET). One four-letter answer, then the Pico closes:
 *   OKAY  kept: every byte arrived, the CRC matched, and the flash read back the same
 *   BAD!  the CRC did not match (as sent, or as read back from the flash): send it again
 *   BIG!  no bytes, or more than the 1.5 MB the movie has (picomovie.js refuses those too)
 *   BUSY  a movie is playing: the console is reading the pad, and nothing is written meanwhile
 *   MAG?  not an upload
 * The movie's first 4 KB (its header) are kept in RAM and written LAST, after the old movie's first sector is erased at the
 * start: a cut-off upload leaves no movie, never half of one that looks whole (the player's own CRC would also refuse it).
 */
#ifndef TASUP_H
#define TASUP_H
#include <stdint.h>

#define TASUP_MAX     0x180000u          /* the movie's room: main.c's 1.5 MB check, picomovie.js's limit */
#define TASUP_SECTOR  4096u              /* the flash's erase sector */
#define TASUP_PORT    3340

enum { TU_PENDING = 0, TU_OKAY, TU_BAD, TU_BIG, TU_BUSY, TU_MAGIC };

typedef struct {
  uint8_t hdr[12];
  uint32_t hdrLen, size, crc, got, runCrc, secLen, result, invalidated;
  uint8_t sec0[TASUP_SECTOR];            /* the movie's first sector, written last */
  uint8_t sec[TASUP_SECTOR];             /* the sector arriving */
} tasup_t;

/* What the platform does (tasnet.c on the Pico; the test's own on the PC). */
int tasup_busy(void);                                                /* a movie is playing */
void tasup_invalidate(void);                                         /* erase the movie's first sector: no movie until the end */
void tasup_write(uint32_t offset, const uint8_t *data, uint32_t len); /* erase the sector at offset (a multiple of 4096), write len bytes */
uint32_t tasup_verify(uint32_t size);                                /* the CRC-32 of the movie's first size bytes, read back */

void tasup_reset(tasup_t *u);
/* Bytes from the network: how many it took (all of them, until the answer is decided; then none). */
uint32_t tasup_feed(tasup_t *u, const uint8_t *d, uint32_t n);
uint32_t tasup_result(const tasup_t *u);
/* The four-letter answer for a result (TU_OKAY...): four bytes, no terminator. */
const char *tasup_reply(uint32_t result);
uint32_t tasup_crc32(uint32_t crc, const uint8_t *d, uint32_t n);    /* a running CRC-32: start at 0 */
uint32_t tasup_size(void);                                           /* sizeof(tasup_t), for the test */

#endif
