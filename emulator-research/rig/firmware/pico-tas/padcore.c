/*
 * pico-tas/padcore.c - THE CONTROLLER, BYTE BY BYTE (2026-10-02). What a Raspberry Pi Pico on a console's controller
 * port answers to each byte the console sends: a digital pad (SCPH-1080) or a DualShock (SCPH-1200), with the buttons
 * and sticks of a console movie's next controller read put in at each 42h, and at each 43h outside config mode, which
 * answers with the same poll - the "For a console" export of the page's console movies (our emulator
 * ConsoleMovie.perRead), which counts reads, not frames.
 *
 * The rules are our emulator and DualShock, written out in C line for line (their comments say
 * where each rule was measured). The DualShock's ANALOG button is the movie's: pressed before the packets the
 * movie lists, as ConsoleMovie.feeder presses it - at the address byte, while the pad is idle.
 * tools/picotest.js builds THIS file to WebAssembly, puts it in the emulator's controller port and requires the
 * console to run exactly as with the emulator's own pad playing the same movie, frame by frame.
 *
 * ONE DIFFERENCE OF FORM, NOT OF RESULT. The emulator's transfer(dataIn) answers a byte knowing the byte; a device on
 * the cable cannot - its bits go out while the console's come in. So the answer is pad_peek(), worked out BEFORE the
 * byte, and pad_take() is what the byte does. They give what transfer() gives because no answer depends on the byte
 * it answers (checked case by case against DualShock.transfer): the command byte's answer is always the ID byte; a
 * poll's bytes are made at its 42h (or 43h); 46h/47h/4Ch change bytes 4-7 at byte 2; 4Dh answers each of bytes 2-7 with the
 * OLD mapping entry before storing the new one - so the old mapping is put out whole at 4Dh. pad_byte() is the two
 * together, and is what the test runs.
 *
 * Freestanding: no library, no allocation. The firmware (main.c) and the test link the same file.
 */
#include "padcore.h"

enum { CMD_IDLE, CMD_READY, CMD_READ, CMD_CONFIG, CMD_SET_ANALOG, CMD_GET_ANALOG, CMD_46, CMD_47, CMD_4C, CMD_RUMBLE };
#define MOTOR_SMALL 0
#define MOTOR_LARGE 1

static void zero(uint8_t *b, int n) { for (int i = 0; i < n; i++) b[i] = 0; }

/* The next read of the movie into the pad (our emulator, mode false). */
static void take_read(pad_t *p) {
  if (p->next < p->reads) {
    const uint8_t *e = p->movie + p->next * p->entry;
    p->buttons = (uint16_t)(e[0] | (e[1] << 8));
    if (p->entry >= 6) for (int k = 0; k < 4; k++) p->axes[k] = e[2 + k];
  } else {
    p->buttons = 0xFFFF;
    for (int k = 0; k < 4; k++) p->axes[k] = 0x80;
  }
  if (p->forceReads) { p->buttons &= (uint16_t)~p->forceLow; p->forceReads--; }   /* a press asked for over USB (padcore.h) */
  p->next++;
}

/* ---- the DualShock -------------------------------------------------------------------------------------------- */
static uint8_t ds_halfwords(const pad_t *p) { return (p->configMode || p->analogMode) ? 3 : 1; }
static uint8_t ds_id(const pad_t *p) {
  uint8_t mode = p->configMode ? 0xF : (p->analogMode ? 0x7 : 0x4);
  return (uint8_t)((mode << 4) | ds_halfwords(p));
}
static void ds_poll(pad_t *p) {
  p->tx[0] = ds_id(p);
  p->tx[1] = p->statusByte;
  p->tx[2] = p->buttons & 0xFF;
  p->tx[3] = (p->buttons >> 8) & 0xFF;
  if (p->analogMode || p->configMode) for (int k = 0; k < 4; k++) p->tx[4 + k] = p->axes[k];
  else for (int k = 0; k < 4; k++) p->tx[4 + k] = 0;
}
static void ds_fill(pad_t *p, const uint8_t *b) {
  p->tx[0] = ds_id(p);
  p->tx[1] = p->statusByte;
  for (int i = 0; i < 6; i++) p->tx[2 + i] = b ? b[i] : 0;
}
static void ds_reset_rumble(pad_t *p) {
  for (int i = 0; i < 6; i++) p->rumbleConfig[i] = 0xFF;
  p->motors[0] = p->motors[1] = 0;
}
static void ds_end_packet(pad_t *p) { p->command = CMD_IDLE; p->step = 0; }
/* The ANALOG button, pressed while the pad is idle: DualShock.toggleAnalog / applyAnalogToggle. */
static void ds_toggle(pad_t *p) {
  if (p->analogLocked) return;               /* a game's 44h locked it: the press does nothing */
  p->analogMode = !p->analogMode;
  ds_reset_rumble(p);
  if (!p->dualshockEnabled) return;          /* nothing to report to: no game asked */
  if (p->analogMode) p->statusByte = 0x00;   /* "the player changed the mode" */
  else { p->configMode = 0; p->dualshockEnabled = 0; p->statusByte = 0x5A; }   /* a plain digital pad again */
}

static uint8_t ds_peek(const pad_t *p) {
  if (p->command == CMD_IDLE) return 0xFF;
  if (p->command == CMD_READY) return ds_id(p);
  return p->tx[p->step];
}

static void ds_take(pad_t *p, uint8_t in, uint8_t *ack) {
  if (p->command == CMD_IDLE) {
    /* The address byte: 01h is a controller; anything else (81h, a memory card) is not us - silent. A packet begins:
     * the ANALOG presses that fell before it are made now, while the pad is idle (SIO.addressed). */
    if (in == 0x01) {
      while (p->pressNext < p->npresses && p->presses[p->pressNext] <= p->packets) { ds_toggle(p); p->pressNext++; }
      p->packets++;
      p->command = CMD_READY; p->step = 0; *ack = 1;
    } else *ack = 0;
    return;
  }
  p->rx[p->step] = in;
  if (p->command == CMD_READY) {
    static const uint8_t info47[6] = { 0, 0, 0x02, 0x00, 0x01, 0x00 };
    p->responseLength = (uint8_t)((ds_halfwords(p) + 1) * 2);
    switch (in) {
      case 0x42: p->command = CMD_READ; take_read(p); ds_poll(p); break;
      case 0x43:
        /* Outside config mode the poll, and a read: Crash Bandicoot - Warped reads its pad this way (our emulator). */
        p->command = CMD_CONFIG;
        if (!p->configMode) { take_read(p); ds_poll(p); } else ds_fill(p, 0);
        break;
      case 0x44:
        if (!p->configMode) { *ack = 0; return; }
        p->command = CMD_SET_ANALOG; ds_fill(p, 0); ds_reset_rumble(p);
        break;
      case 0x45: {
        if (!p->configMode) { *ack = 0; return; }
        uint8_t info45[6] = { 0x01, 0x02, (uint8_t)(p->analogMode ? 1 : 0), 0x02, 0x01, 0x00 };
        p->command = CMD_GET_ANALOG; ds_fill(p, info45);
        break;
      }
      case 0x46: if (!p->configMode) { *ack = 0; return; } p->command = CMD_46; ds_fill(p, 0); break;
      case 0x47: if (!p->configMode) { *ack = 0; return; } p->command = CMD_47; ds_fill(p, info47); break;
      case 0x4C: if (!p->configMode) { *ack = 0; return; } p->command = CMD_4C; ds_fill(p, 0); break;
      case 0x4D:
        if (!p->configMode) { *ack = 0; return; }
        /* Each of bytes 2-7 is answered with the old mapping entry, then the new one stored: the old mapping whole. */
        p->command = CMD_RUMBLE; ds_fill(p, p->rumbleConfig);
        break;
      default: *ack = 0; return;
    }
  } else {
    switch (p->command) {
      case CMD_READ:
        if (p->dualshockEnabled) {
          if (p->step >= 2 && p->step < 8) {
            uint8_t m = p->rumbleConfig[p->step - 2];
            if (m <= MOTOR_LARGE) p->motors[m] = in;
          }
        } else if (p->step == 3) {
          uint8_t on = (p->rx[2] & 0xC0) == 0x40 && (p->rx[3] & 0x01) != 0;
          p->motors[MOTOR_SMALL] = on ? 255 : 0;
        }
        break;
      case CMD_CONFIG:
        if (p->step == p->responseLength - 1) {
          p->configMode = (p->rx[2] == 1);
          if (p->configMode) { p->dualshockEnabled = 1; p->statusByte = 0x5A; }
        }
        break;
      case CMD_SET_ANALOG:
        if (p->step == 2) { if (in == 0x00 || in == 0x01) p->analogMode = (in == 0x01); }
        else if (p->step == 3) { if (in == 0x02 || in == 0x03) p->analogLocked = (in == 0x03); }
        break;
      case CMD_46:
        if (p->step == 2) {
          if (in == 0x00) { p->tx[4] = 0x01; p->tx[5] = 0x02; p->tx[6] = 0x00; p->tx[7] = 0x0A; }
          else if (in == 0x01) { p->tx[4] = 0x01; p->tx[5] = 0x01; p->tx[6] = 0x01; p->tx[7] = 0x14; }
        }
        break;
      case CMD_47:
        if (p->step == 2 && in != 0x00) p->tx[4] = p->tx[5] = p->tx[6] = p->tx[7] = 0;
        break;
      case CMD_4C:
        if (p->step == 2) {
          if (in == 0x00) { p->tx[4] = 0x00; p->tx[5] = 0x04; }
          else if (in == 0x01) { p->tx[4] = 0x00; p->tx[5] = 0x07; }
        }
        break;
      case CMD_RUMBLE:
        if (p->step >= 2 && p->step < 8) p->rumbleConfig[p->step - 2] = in;
        if (p->step == 7) {
          int small = 0, large = 0;
          for (int i = 0; i < 6; i++) { if (p->rumbleConfig[i] == MOTOR_SMALL) small = 1; if (p->rumbleConfig[i] == MOTOR_LARGE) large = 1; }
          if (!small) p->motors[MOTOR_SMALL] = 0;
          if (!large) p->motors[MOTOR_LARGE] = 0;
        }
        break;
    }
  }
  p->step = (uint8_t)((p->step + 1) % p->responseLength);
  *ack = p->step != 0;
  if (p->step == 0) { ds_end_packet(p); zero(p->rx, 8); zero(p->tx, 8); }
}

/* ---- the digital pad ------------------------------------------------------------------------------------------ */
static uint8_t dp_peek(const pad_t *p) {
  if (p->phase == 1) return 0x41;
  if (p->phase == 2) return p->stx[p->pos];
  return 0xFF;
}
static void dp_take(pad_t *p, uint8_t in, uint8_t *ack) {
  switch (p->phase) {
    case 0:
      if (in != 0x01) { p->phase = -1; *ack = 0; return; }
      p->phase = 1; *ack = 1; return;
    case 1: {
      if (in != 0x42) { p->phase = -1; *ack = 0; return; }
      take_read(p);
      uint16_t w = p->buttons | 0x0006;                 /* no stick buttons: L3 and R3 always released */
      p->stx[0] = 0x5A; p->stx[1] = w & 0xFF; p->stx[2] = (w >> 8) & 0xFF;
      p->txn = 3; p->pos = 0; p->phase = 2; *ack = 1; return;
    }
    case 2:
      p->pos++;
      if (p->pos < p->txn) { *ack = 1; return; }
      p->phase = -1; *ack = 0; return;
  }
  *ack = 0;
}

/* ---- the interface -------------------------------------------------------------------------------------------- */
void pad_init(pad_t *p, uint8_t kind, const uint8_t *movie, uint32_t reads, uint8_t entry, const uint32_t *presses, uint32_t npresses) {
  zero((uint8_t *)p, (int)sizeof(pad_t));
  p->ackDraw = 12345u;                 /* SIO_ACK_PAD_SEED: drawn from power-on */
  p->kind = kind; p->movie = movie; p->reads = reads; p->entry = entry;
  p->presses = presses; p->npresses = presses ? npresses : 0;
  p->buttons = 0xFFFF;
  for (int k = 0; k < 4; k++) p->axes[k] = 0x80;
  p->statusByte = 0x5A;
  ds_reset_rumble(p);
  p->responseLength = 4;
}
void pad_select(pad_t *p) {
  p->silent = 0;
  p->byteNo = 0;
  if (p->kind == PAD_DUALSHOCK) ds_end_packet(p);
  else { p->phase = 0; p->pos = 0; p->txn = 0; }
}
void pad_deselect(pad_t *p) { pad_select(p); }
/* A DualShock that let go (no /ACK: an address not 01h, a refused command, the packet's last byte) is silent until the
 * next select: the digital pad's phase -1, our emulator. Every device on the port hears every
 * byte, the memory card's too. */
uint8_t pad_peek(const pad_t *p) {
  if (p->silent) return 0xFF;
  if (p->kind == PAD_DUALSHOCK) return ds_peek(p);
  if (p->kind == PAD_DIGITAL) return dp_peek(p);
  return 0xFF;
}
void pad_take(pad_t *p, uint8_t in, uint8_t *ack) {
  p->lastByte = p->byteNo; if (p->byteNo < 255) p->byteNo++;   /* every byte of the select, as SIO.padByte */
  if (p->silent) { *ack = 0; return; }
  if (p->kind == PAD_DUALSHOCK) { ds_take(p, in, ack); if (!*ack) p->silent = 1; }
  else if (p->kind == PAD_DIGITAL) dp_take(p, in, ack);
  else *ack = 0;
}
uint8_t pad_byte(pad_t *p, uint8_t in, uint8_t *ack) {
  uint8_t out = pad_peek(p);
  pad_take(p, in, ack);
  return out;
}
uint32_t pad_size(void) { return (uint32_t)sizeof(pad_t); }

/* ---- the /ACK's place ------------------------------------------------------------------------------
 * our emulator: one place or two is the PAD (hwtests/pad-ack-hist and pad-ack-gap, 2026-11-12). A Sony digital pad acknowledges
 * once a byte, SIO_ACK_DIGITAL cycles after the byte's last clock edge, on every console - which the Pico sees. A DualShock at one
 * of two places ~190-235 apart from the console's write: SIO_ACK_PAD_LO with the share SIO_ACK_PAD_P, else _HI,
 * drawn per acknowledged byte by mulberry32 from SIO_ACK_PAD_SEED at power-on, as the emulator draws them, so a movie recorded
 * there gets its acknowledges in the same places. Bytes past the fourth take the fourth's. The shares as integers: u / 2^32 < P
 * exactly when u < ceil(P * 2^32). The emulator draws one sequence for both ports' DualShocks; the Pico one a port, the same
 * while only one port plays a DualShock. */
static const uint16_t ACK_DIGITAL[4] = { 527, 509, 517, 515 };
static const uint16_t ACK_LO[4] = { 476, 459, 412, 378 }, ACK_HI[4] = { 663, 692, 641, 613 };
static const uint32_t ACK_TH[4] = { 725849474u, 2370821948u, 3414499001u, 936302871u };   /* ceil(P * 2^32), P 0.169 0.552 0.795 0.218 */
uint8_t pad_ack_edge(const pad_t *p) { return p->kind == PAD_DIGITAL; }
uint32_t pad_ack_place(pad_t *p) {
  const int k = p->lastByte < 3 ? p->lastByte : 3;
  if (p->kind == PAD_DIGITAL) return ACK_DIGITAL[k];
  uint32_t t = (p->ackDraw += 0x6D2B79F5u);
  t = (t ^ (t >> 15)) * (t | 1u);
  t ^= t + (t ^ (t >> 7)) * (t | 61u);
  t ^= t >> 14;
  return t < ACK_TH[k] ? ACK_LO[k] : ACK_HI[k];
}
