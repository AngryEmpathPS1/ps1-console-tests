/* A copy of pico-serial/servo.c - the TAS Pico carries the RESET servo too. Keep the two alike. */
/* pico-serial's RESET servo (servo.c, 2026-11-07): a hobby servo on GP16 that presses the console's RESET button. */
#ifndef PICO_SERIAL_SERVO_H
#define PICO_SERIAL_SERVO_H
#include <stdbool.h>
#include <stdint.h>

void servo_init(void);                                  /* GP16 as 50 Hz PWM, no pulses yet (the servo limp) */
bool servo_move(uint32_t us);                           /* a pulse of us (500-2500) held for SERVO_SETTLE_MS, then limp; 0: limp now */
bool servo_press(uint32_t restUs, uint32_t pressUs, uint32_t holdMs);   /* to pressUs, hold, back to restUs, then limp */
bool servo_move_at(uint32_t us, uint32_t rate);             /* rate: us of pulse a second to glide at, 0 = at once */
bool servo_press_at(uint32_t restUs, uint32_t pressUs, uint32_t holdMs, uint32_t rate);
void servo_task(void);                                  /* every turn of the main loop */
bool servo_busy(void);
int servo_command(const char *l, char *out, int outLen);   /* "V <us>" / "R <rest> <press> <hold>" / "K": 1 if it was a servo command */

#endif
