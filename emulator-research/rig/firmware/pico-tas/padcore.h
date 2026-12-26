/*
 * pico-tas/padcore.h - the controller a Raspberry Pi Pico plays a console movie through (2026-10-02). See padcore.c.
 */
#ifndef PADCORE_H
#define PADCORE_H
#include <stdint.h>

#define PAD_NONE      0
#define PAD_DIGITAL   1          /* SCPH-1080: ID 41h, two button bytes */
#define PAD_DUALSHOCK 2          /* SCPH-1200: digital until a game asks, analog (73h) and config (F3h) modes */

typedef struct {
  /* The movie: this port's controller reads (42h, and 43h outside config mode) in order, `entry` bytes each - the
   * buttons as they go on the wire (16 bits, active low), then for a DualShock the sticks RX RY LX LY. A port whose
   * reads have run out holds nothing pressed. */
  const uint8_t *movie;
  uint32_t reads, next;
  uint8_t entry, kind;
  uint16_t buttons;
  uint8_t axes[4];
  /* the digital pad (our emulator) */
  int8_t phase;
  uint8_t pos, txn, stx[3];
  /* the DualShock (our emulator) */
  uint8_t analogMode, analogLocked, configMode, dualshockEnabled, statusByte;
  uint8_t rumbleConfig[6], motors[2];
  uint8_t command, step, responseLength;
  uint8_t rx[8], tx[8];
  /* let go (no /ACK): nothing more until the next select - the line is shared with the memory card (our emulator) */
  uint8_t silent;
  /* The DualShock's ANALOG button: pressed once before each packet listed, by number - every exchange the pad
   * is addressed in (01h), counted from 0 - in order. */
  const uint32_t *presses;
  uint32_t npresses, pressNext, packets;
  /* The /ACK's place (pad_ack_place): the DualShock's draw since power-on, and this select's bytes (the last one taken: 0 the address) */
  uint32_t ackDraw;
  uint8_t byteNo, lastByte;
  /* A PRESS ON DEMAND (2026-12-02): the buttons in
   * forceLow are held down for the next forceReads controller reads of this port, then let go. Set from the PC over USB ('X'),
   * never by itself; 0 reads = nothing pressed. */
  uint16_t forceLow;
  uint32_t forceReads;
} pad_t;

void pad_init(pad_t *p, uint8_t kind, const uint8_t *movie, uint32_t reads, uint8_t entry, const uint32_t *presses, uint32_t npresses);
void pad_select(pad_t *p);
void pad_deselect(pad_t *p);
/* The byte the pad puts on the wire for the console's NEXT byte - decided before that byte arrives, as a device on the
 * cable must (bits go out while bits come in). */
uint8_t pad_peek(const pad_t *p);
/* The byte the console sent, which the pad answered with pad_peek's: what it does, and whether the pad acknowledges
 * it (/ACK) - no acknowledge ends the exchange. */
void pad_take(pad_t *p, uint8_t in, uint8_t *ack);
/* Both, as the emulator's devices do it (transfer): the answer to `in`. */
uint8_t pad_byte(pad_t *p, uint8_t in, uint8_t *ack);
uint32_t pad_size(void);
/* The byte just taken was acknowledged: where its /ACK goes, in console CPU cycles (our emulator) - after the
 * byte's last clock edge for a digital pad (pad_ack_edge true), from the console's write of the byte for a DualShock (one of two
 * places, drawn). Call it once for each acknowledged byte, in order. */
uint32_t pad_ack_place(pad_t *p);
uint8_t pad_ack_edge(const pad_t *p);

#endif
