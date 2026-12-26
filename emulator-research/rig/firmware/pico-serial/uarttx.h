/*
 * pico-serial's TRANSMIT RING (2026-11-13): the PC's bytes for a console wait here and the UART's transmit interrupt empties it,
 * so the console's port keeps sending while the main loop is busy elsewhere.
 *
 * WHY. hwtests/sio1-speed on the second SCPH-5501: the PC's bytes went to the console at 49 KB/s at
 * 2,116,800 baud, whose line carries 211 KB/s. The main loop moved them into the UART's 32-byte FIFO once a pass, and a pass with
 * the radio's poll in it takes most of a millisecond - 32 bytes a pass. Here the loop moves what USB has into a 4 KB ring, and
 * the interrupt (the FIFO down to a quarter full: 8 bytes, 38 us at 2,116,800) refills the FIFO as it empties.
 *
 * A RATE CHANGE WAITS FOR THE RING (uarttx_idle): the bytes the PC sent before it asked for a new rate go at the old one, and
 * the bytes behind them stay in USB's buffer until the UART has sent the last (main.c, port2.c). Link mode and the relay write
 * the UART themselves: the ring is emptied (uarttx_drop) and its interrupt off before they do.
 *
 * Header only: each port (main.c's uart0, port2.c's uart1) has its own, its UART's interrupt handler calls uarttx_irq.
 */
#ifndef PICO_SERIAL_UARTTX_H
#define PICO_SERIAL_UARTTX_H
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/sync.h"

#define UARTTX_RING 4096
typedef struct {
    uart_inst_t *uart;
    volatile uint8_t buf[UARTTX_RING];
    volatile uint32_t head, tail;
} uarttx;

static inline void uarttx_init(uarttx *t, uart_inst_t *u) {
    t->uart = u; t->head = t->tail = 0;
    /* the transmit interrupt when the FIFO is at or below a quarter (TXIFLSEL 1: 8 of 32) */
    hw_write_masked(&uart_get_hw(u)->ifls, 1u << UART_UARTIFLS_TXIFLSEL_LSB, UART_UARTIFLS_TXIFLSEL_BITS);
}
static inline uint32_t uarttx_room(const uarttx *t) { return UARTTX_RING - (t->head - t->tail); }
static inline bool uarttx_empty(const uarttx *t) { return t->head == t->tail; }
/* nothing in the ring, the FIFO or the shifter (a rate may change now) */
static inline bool uarttx_idle(const uarttx *t) {
    return uarttx_empty(t) && !(uart_get_hw(t->uart)->fr & UART_UARTFR_BUSY_BITS);
}
static inline void uarttx_txim(uarttx *t, bool on) {
    if (on) hw_set_bits(&uart_get_hw(t->uart)->imsc, UART_UARTIMSC_TXIM_BITS);
    else hw_clear_bits(&uart_get_hw(t->uart)->imsc, UART_UARTIMSC_TXIM_BITS);
}
/* the FIFO filled from the ring; the interrupt on while the ring has more (it fires as the FIFO falls past its level, so the
 * FIFO is filled first, above that level) */
static inline void uarttx_fill(uarttx *t) {
    uart_hw_t *hw = uart_get_hw(t->uart);
    while (t->tail != t->head && !(hw->fr & UART_UARTFR_TXFF_BITS)) { hw->dr = t->buf[t->tail % UARTTX_RING]; t->tail++; }
    uarttx_txim(t, t->tail != t->head);
}
/* from the UART's interrupt handler */
static inline void uarttx_irq(uarttx *t) {
    if (uart_get_hw(t->uart)->mis & UART_UARTMIS_TXMIS_BITS) uarttx_fill(t);
}
/* from the main loop: n bytes (n <= uarttx_room) */
static inline void uarttx_put(uarttx *t, const uint8_t *b, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) t->buf[(t->head + i) % UARTTX_RING] = b[i];
    const uint32_t s = save_and_disable_interrupts();
    t->head += n;
    uarttx_fill(t);
    restore_interrupts(s);
}
static inline void uarttx_drop(uarttx *t) {
    const uint32_t s = save_and_disable_interrupts();
    uarttx_txim(t, false);
    t->tail = t->head;
    restore_interrupts(s);
}
#endif
