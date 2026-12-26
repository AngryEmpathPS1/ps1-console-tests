/* pico-dbcap/main.c - THE PICO THAT RECEIVES THE CART ROM'S DB-25 PIPE (cart ROM v4, 2026-11-17). The GameShark's
 * 25-pin port (the Datel Comms Link, psx-spx "Datel DB25 Comms Link Protocol") as a second way out of the console beside SIO1: wiring is
 * in cartrom/README.md ("The DB-25 pipe"). A Pico or Pico 2 (RP2350's pins are 5 V tolerant; the RP2040's are not - the 1 kOhm series
 * resistors are what the owner chose: ~1.5 mA through the clamps), powered over USB BEFORE the console, shows up as a serial port and
 * streams every byte the console writes to 1F060008h to the PC, unchanged; tools/dbcapread.js (through tools/serialbridge.ps1) puts them
 * in a file for tools/cartsnap.js.
 *   GP0-GP7  DB-25 pins 2-9, data 0-7 (inputs, never driven)       GP8  pin 11, ACK from the cart (input)
 *   GP9      pin 10, STB to the cart (output: 1 = a byte is pending)   GND  pin 25
 * A status line ("DBCAP bytes=.. frames=.. ok=.. bad=.. held=.. diff=.. stage=..") goes to the same stream ONLY while the console has been
 * quiet for 2 s (it must not land inside a frame). One-byte commands over the serial port: '0' / '1' STB mode (dbcore.h), 's' / 'S' the data
 * sample at the ACK edge or 8 cycles after (the default: 'S', the later one - see the sample's comment in main()), '?' a status line now. */
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/gpio.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "dbcore.h"
#include "dbcap.pio.h"

#define PIN_D0 0
#define PIN_ACK 8
#define PIN_STB 9
#define PIN_RESET 10                    /* the console's /RESET (v5, 'R'): low for 100 ms, then let go - never driven high; wiring in cartrom/README.md */

int main(void) {
    stdio_init_all();
    gpio_init(PIN_STB); gpio_set_dir(PIN_STB, GPIO_OUT); gpio_put(PIN_STB, 0);
    gpio_init(PIN_RESET); gpio_set_dir(PIN_RESET, GPIO_IN); gpio_disable_pulls(PIN_RESET);
    PIO pio = pio0;
    const uint sm = pio_claim_unused_sm(pio, true);
    const uint off = pio_add_program(pio, &dbcap_program);
    pio_sm_config c = dbcap_program_get_default_config(off);
    sm_config_set_in_pins(&c, PIN_D0);
    sm_config_set_in_shift(&c, false, true, 16);        /* shift left, autopush every 16 bits: sample 0 in the high byte, sample 1 the low */
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    for (int i = 0; i < 9; i++) { pio_gpio_init(pio, PIN_D0 + i); gpio_pull_down(PIN_D0 + i); }
    pio_sm_init(pio, sm, off, &c);
    pio_sm_set_consecutive_pindirs(pio, sm, PIN_D0, 9, false);
    pio_sm_set_enabled(pio, sm, true);
    /* THE DATA SAMPLE (2026-11-17, our logs: sample 0 - the ACK edge's first sample - read 1 of 5 frames good on the SCPH-1001 (byte sums off by 1-14,
     * 12,957 ACKs whose two samples differed); sample 1 - 8 state-machine cycles later - read 5 of 5, 35,120 bytes, none bad. The data lines are still settling at the edge. So 1 is the default. */
    uint32_t mode = 0, sample = 1;
    dbcap_init(mode, sample);
    dbcap_set_listen_only(1);           /* this firmware has no feed code: a v5 cart's request must not take STB low for good (dbcore.h) */
    /* THE DATA LINES CAN NOT BE DRIVEN, in the pad itself (2026-11-17): the pads' output-disable bit on GP0-GP8, set last (gpio_set_function,
     * which pio_gpio_init calls, clears it) - whatever the PIO or the SIO says, the pad stays high-Z. The status line reads it back: od, the SIO's output enables, the PIO's pad enables. */
    for (uint i = PIN_D0; i <= PIN_ACK; i++) hw_set_bits(&pads_bank0_hw->io[i], PADS_BANK0_GPIO0_OD_BITS);
    uint32_t last_rx = 0, last_status = 0, last_stb = 2;
    uint8_t buf[256];
    for (;;) {
        while (!pio_sm_is_rx_fifo_empty(pio, sm)) {
            const uint32_t w = pio_sm_get(pio, sm) & 0xFFFF;
            dbcap_ack(w >> 8, w & 0xFF);
            last_rx = to_ms_since_boot(get_absolute_time());
        }
        const uint32_t stb = dbcap_stb();
        if (stb != last_stb) { gpio_put(PIN_STB, stb); last_stb = stb; }
        if (mode == 1 && !stb) { busy_wait_us(5); dbcap_rearm(); }
        const uint32_t n = dbcap_pop(buf, sizeof buf);
        if (n) stdio_put_string((const char *)buf, (int)n, false, false);
        const int ch = getchar_timeout_us(0);
        if (ch == '0' || ch == '1') { mode = (uint32_t)(ch - '0'); dbcap_init(mode, sample); last_stb = 2; }
        else if (ch == 's' || ch == 'S') { sample = ch == 'S'; dbcap_init(mode, sample); last_stb = 2; }
        else if (ch == 'R') { gpio_put(PIN_RESET, 0); gpio_set_dir(PIN_RESET, GPIO_OUT); busy_wait_ms(100); gpio_set_dir(PIN_RESET, GPIO_IN); gpio_disable_pulls(PIN_RESET); printf("\nRESET 100ms\n"); }
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        if (ch == '?' || (now - last_status > 1000 && now - last_rx > 2000 && dbcap_stat(DB_STAT_FILL) == 0)) {
            last_status = now;
            uint32_t od = 0;
            for (uint i = 0; i < 23; i++) if (pads_bank0_hw->io[i] & PADS_BANK0_GPIO0_OD_BITS) od |= 1u << i;
            printf("DBCAP bytes=%u frames=%u ok=%u bad=%u held=%u diff=%u stage=%u mode=%u sample=%u listen=1 od=%06x oe=%06x padoe=%06x\n", (unsigned)dbcap_stat(DB_STAT_BYTES), (unsigned)dbcap_stat(DB_STAT_FRAMES),
                   (unsigned)dbcap_stat(DB_STAT_OK), (unsigned)dbcap_stat(DB_STAT_BAD), (unsigned)dbcap_stat(DB_STAT_HELD), (unsigned)dbcap_stat(DB_STAT_DIFF),
                   (unsigned)dbcap_stat(DB_STAT_LASTSTAGE), (unsigned)mode, (unsigned)sample, (unsigned)od, (unsigned)(sio_hw->gpio_oe & 0x7FFFFF), (unsigned)(pio0->dbg_padoe & 0x7FFFFF));
        }
    }
}
