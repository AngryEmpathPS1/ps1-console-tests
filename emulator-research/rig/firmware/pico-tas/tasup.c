/*
 * pico-tas/tasup.c - a movie sent over the network, the upload's logic (see tasup.h). No Pico SDK: tools/picotest.js builds this
 * same file to WebAssembly and feeds it uploads cut every way, wrong CRCs, sizes and a busy player.
 */
#include "tasup.h"

static void copy(uint8_t *d, const uint8_t *s, uint32_t n) { while (n--) *d++ = *s++; }

uint32_t tasup_crc32(uint32_t crc, const uint8_t *d, uint32_t n) {
  uint32_t c = ~crc;
  for (uint32_t i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
  return ~c;
}

void tasup_reset(tasup_t *u) {
  u->hdrLen = u->size = u->crc = u->got = u->runCrc = u->secLen = u->result = u->invalidated = 0;
}

static uint32_t le32(const uint8_t *b) { return b[0] | (b[1] << 8) | (b[2] << 16) | ((uint32_t)b[3] << 24); }

/* All of it here: the last part sector, then the first (the header) - and only then is there a movie. */
static void finish(tasup_t *u) {
  if (u->secLen) tasup_write((u->got - u->secLen), u->sec, u->secLen);
  tasup_write(0, u->sec0, u->size < TASUP_SECTOR ? u->size : TASUP_SECTOR);
  if (u->runCrc != u->crc) u->result = TU_BAD;                       /* as sent */
  else if (tasup_verify(u->size) != u->crc) u->result = TU_BAD;      /* as the flash kept it */
  else u->result = TU_OKAY;
}

uint32_t tasup_feed(tasup_t *u, const uint8_t *d, uint32_t n) {
  uint32_t used = 0;
  while (used < n && !u->result) {
    if (u->hdrLen < 12) {                                              /* "PTAS", size, CRC */
      u->hdr[u->hdrLen++] = d[used++];
      if (u->hdrLen < 12) continue;
      if (u->hdr[0] != 'P' || u->hdr[1] != 'T' || u->hdr[2] != 'A' || u->hdr[3] != 'S') { u->result = TU_MAGIC; break; }
      u->size = le32(u->hdr + 4); u->crc = le32(u->hdr + 8);
      if (u->size == 0 || u->size > TASUP_MAX) { u->result = TU_BIG; break; }
      if (tasup_busy()) { u->result = TU_BUSY; break; }
      continue;
    }
    if (!u->invalidated) { tasup_invalidate(); u->invalidated = 1; }  /* the old movie is gone from the first byte */
    uint32_t take = n - used, left = u->size - u->got;
    if (take > left) take = left;
    if (u->got < TASUP_SECTOR) {                                       /* the first sector: kept for last */
      uint32_t room = TASUP_SECTOR - u->got;
      if (take > room) take = room;
      copy(u->sec0 + u->got, d + used, take);
    } else {
      uint32_t room = TASUP_SECTOR - u->secLen;
      if (take > room) take = room;
      copy(u->sec + u->secLen, d + used, take);
      u->secLen += take;
    }
    u->runCrc = tasup_crc32(u->runCrc, d + used, take);
    u->got += take; used += take;
    if (u->secLen == TASUP_SECTOR) { tasup_write(u->got - TASUP_SECTOR, u->sec, TASUP_SECTOR); u->secLen = 0; }
    if (u->got == u->size) finish(u);
  }
  return used;
}

uint32_t tasup_result(const tasup_t *u) { return u->result; }

const char *tasup_reply(uint32_t result) {
  switch (result) {
    case TU_OKAY: return "OKAY";
    case TU_BAD: return "BAD!";
    case TU_BIG: return "BIG!";
    case TU_BUSY: return "BUSY";
    default: return "MAG?";
  }
}

uint32_t tasup_size(void) { return sizeof(tasup_t); }
