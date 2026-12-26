/*
 * pico-audio - a Raspberry Pi Pico 2 and a PCM1808 ADC board as the PlayStation's audio capture (2026-10-30).
 *
 * WHY. We compare our emulated SPU against what a real console puts out, and the Pico's own ADC (about 9 effective bits) is
 * too coarse for that. The PCM1808 is a 24-bit stereo ADC, 99 dB typical (TI SLES177B), on a small board. NOTHING HERE HAS RUN
 * ON HARDWARE: built, and checked against a model of the chip by tools/audiocaptest.js, no more.
 *
 * WHAT IT IS. The Pico is the clock master: the ADC runs in slave mode with SCK, BCK and LRCK from PIO (pcm1808.pio), its data
 * goes by DMA into a ring, and the main loop packs the ring into blocks (block.h) for a USB CDC serial port. The PC end is
 * tools/audiocap.js through tools/audiobridge.ps1. All of it is one thread and no interrupts of ours: the DMA runs by itself,
 * so a slow PC costs blocks, which the block counter reports, and never moves a clock.
 *
 * WIRING (the rig's pages has the board's side of it):
 *   GP18 (pin 24) -> BCK     GP19 (pin 25) <- OUT     GP20 (pin 26) -> LRC     GP21 (pin 27) -> SCK
 *   and the loopback's DAC board (README part K): GP18 -> its BCK, GP20 -> its LCK (the same two wires), GP22 (pin 29) -> DIN
 * The clocks stay on from power-up, whether or not the PC is listening: the ADC needs 8960/fs = 203 ms after its reset before
 * DOUT is valid and then fades in (section 7.3.4), and halting SCK resets it (7.4.2), so a start command only begins sending
 * and a capture never opens on a fade.
 *
 * COMMANDS, one byte from the PC: 'S' stream the ADC, 'P' stream the test pattern (no ADC needed), 'X' stop, 'I' status; and
 * two for the AV rig's selectors: 'a', 'b' or 'u', then a console '1'-'8' (video A, video B, the audio), answered by a status line.
 * The loopback's DAC (THE LOOPBACK, below; dac.h): 'T' the tone, 'M' / 'm' the multitone on the left / right, 'Z' zeros (its
 * stop, and how it powers up), 'v' then one byte n: the next signal's level, n dB under full scale (6-140, default 10). These
 * only change what plays: the clocks, and so the ADC and any stream, run on untouched.
 * The status line, 'PSXI key=value ...\n', answers X and I, after any blocks already queued, and every selector or DAC command.
 */
#include <stdbool.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "tusb.h"
#include "pcm1808.pio.h"
#include "stream.h"
#include "dac.h"

#define PIN_BCK   18
#define PIN_DOUT  19
#define PIN_LRCK  20   /* BCK + 2: the two are one side-set (pcm1808.pio) */
#define PIN_SCK   21
#define PIN_DIN   22   /* the loopback's PCM5102A: pcm1808_i2s's OUT pin */

/* THE AV RIG (2026-11-08): this Pico is also "Pico A", the rig's three selectors and its SYNC line. NOTHING OF IT HAS RUN ON
 * HARDWARE. the rig's pages has the wiring.
 *
 * THE SELECTORS. Three relay trees each pick one console of eight: video A (capture card 1), video B (capture card 2) and the
 * audio (left and right together, to the PCM1808). A tree is seven SPDT relays in three ranks (4, 2, 1); a rank's relays share one
 * select bit, so a tree is three bits and the rig nine, GP2-GP10, each through a ULN2803 channel that sinks the relay boards'
 * active-low inputs (a bit's fan-out, up to eight inputs on the audio tree, is more than a Pico pin should drive). A relay at rest
 * passes its lower input (NC), so with every pin low - at power-up, and before this firmware runs - video A and the audio hold
 * console 1 and video B, whose tree is wired the other way round, console 8: never one console on both cards, whose two 75-ohm
 * loads would halve its picture. A request for that is refused. */
#define PIN_SEL0  2          /* GP2-4 video A bits 0-2, GP5-7 video B, GP8-10 audio */
#define PIN_SYNC  11         /* SYNC out: turns over every SYNC_FRAMES frames (pcm1808.pio pcm1808_sync), to pico-sync's GP20 */
#define SYNC_FRAMES 65536u   /* 1.486 s at 44,097 Hz */
static uint8_t sel[3] = { 1, 8, 1 };   /* the console on video A, video B, the audio */
static int selErr = 0;                 /* the last request: 0 done, 1 not a console 1-8, 2 the other card has it */

static void selApply(void) {
    const uint8_t bits[3] = { (uint8_t)(sel[0] - 1), (uint8_t)(8 - sel[1]), (uint8_t)(sel[2] - 1) };
    for (uint t = 0; t < 3; t++) for (uint b = 0; b < 3; b++) gpio_put(PIN_SEL0 + 3 * t + b, (bits[t] >> b) & 1);
}
static void selInit(void) {
    for (uint p = PIN_SEL0; p < PIN_SEL0 + 9; p++) { gpio_init(p); gpio_set_dir(p, GPIO_OUT); gpio_put(p, 0); }
    selApply();
}
static void selSet(uint which, int console) {
    if (console < 1 || console > 8) { selErr = 1; return; }
    if (which < 2 && sel[1 - which] == console) { selErr = 2; return; }
    sel[which] = (uint8_t)console; selErr = 0; selApply();
}

/* THE CLOCK. One PLL and integer dividers only, so the clocks carry the PLL's jitter and no more; a fractional PIO divider
 * would add a one-system-clock pattern, about 10 ns, on SCK. An exact 44,100 Hz cannot be made: 256 fs is 11.2896 MHz, which
 * is 12 MHz x 588/625, and the PLL has no way to divide by 625 (REFDIV must leave the reference at 5 MHz or more).
 * Every legal setting was searched (REFDIV 1-2, FBDIV 16-320, VCO 750-1600 MHz, post dividers 1-7, sys clock 48-150 MHz,
 * 2-40 sys clocks to an SCK with its duty in 40-60%). Nearest:
 *     12 MHz x 127 = 1524 MHz VCO, / 5 / 3 = 101.6 MHz, / 9 = 11,288,889 Hz SCK, / 4 = 2,822,222 Hz BCK, / 64 = 44,097.22 Hz
 * which is 2.78 Hz, or 63 ppm, under 44,100. The next best are +116 ppm and -344 ppm. The Pico's crystal is a tolerance on top,
 * and the console's clock is not locked to this one anyway, so a capture is always fitted to the emulator's rate:
 * tools/audiocap.js reports the rate it really got. */
#define PLL_VCO_HZ   1524000000u
#define PLL_DIV1     5
#define PLL_DIV2     3
#define SCK_SYSCLKS  9         /* pcm1808_sck's loop; also the BCK machine's divider, so its tick is one SCK */
#define FS_TEXT      "44097.22"

/* The ring (stream.h) is filled by one DMA channel while a second puts the first back at the start, with no interrupt, no
 * alignment demand and no gap: the PIO's four-word RX FIFO, 45 us of audio, covers the few cycles it takes. (Four, not the
 * eight a joined FIFO gave before 2026-11-10: the same machine now needs its TX FIFO for the DAC.) */
static uint32_t ring[RING_WORDS];
static uint32_t *ringStart = ring;   /* the control channel's source */
static uint dmaData;

static stream_t st;
static bool statusDue;

/* THE LOOPBACK (2026-11-10). A PCM5102A board on the ADC's own BCK and LRCK plays a known signal into the ADC's input, so the
 * recorder can be measured on its own: its gain, delay, noise and frequency response (tools/audiocap.js --loopback). Its data
 * goes out of the I2S machine itself (pcm1808.pio), so playing and recording are locked to the sample: no drift, and the
 * delay is the chips' only. DAC word n and ADC word n share their 32 BCKs, so the table sample the DAC took in the Pico's
 * frame m is answered in ADC frame m plus the chips' delay: the DAC's filter, 22 / fs (SLAS859C table 4; its front page says
 * 20), and the ADC's, 17.4 / fs (SLES177B 6.5) - 39.4 frames by the datasheets, which the loopback measures.
 *
 * The DMA plays dac.h's tables round and round, every one DAC_FRAMES long, from before the machines start until power-off:
 * a data channel paced by the TX FIFO and a control channel that reloads it from dac.next, as the ADC's ring. So the FIFO is
 * full when the program's first `pull` takes word 0 (the left word of frame 0), it never runs dry, and sample i of whatever
 * table is playing goes out in every frame m with m mod DAC_FRAMES = i. A starved DMA would make `pull noblock` take a word
 * of silence instead and put every later word on the other channel; the same starving would stall the ADC's autopush and
 * stop the clocks, so it is no new risk, and the loopback's signals differ by channel so a swap cannot pass unseen. */
static int32_t dacBuf[2][DAC_WORDS];
static dac_t dac;
static uint dacData;

uint32_t streamTxRoom(void) { return tud_cdc_write_available(); }
void streamTxWrite(const uint8_t *b, uint32_t n) { tud_cdc_write(b, n); tud_cdc_write_flush(); }

static void adcClocksStart(void) {
    const PIO pio = pio0;
    const uint smSck = 0, smI2s = 1;
    const uint offSck = (uint)pio_add_program(pio, &pcm1808_sck_program);
    const uint offI2s = (uint)pio_add_program(pio, &pcm1808_i2s_program);

    /* DOUT is a push-pull output (datasheet section 6.5), so no pull. Drive strength stays at the 4 mA default: the board's edges
     * only have to meet 20 ns (section 6.6) over a short wire, and softer edges put less of SCK into the analog side. */
    pio_gpio_init(pio, PIN_BCK); pio_gpio_init(pio, PIN_DOUT); pio_gpio_init(pio, PIN_LRCK); pio_gpio_init(pio, PIN_SCK);
    pio_gpio_init(pio, PIN_DIN);
    gpio_disable_pulls(PIN_DOUT);
    const uint32_t sckMask = 1u << PIN_SCK, i2sMask = (1u << PIN_BCK) | (1u << PIN_LRCK) | (1u << PIN_DIN);
    pio_sm_set_pins_with_mask(pio, smSck, 0, sckMask);
    pio_sm_set_pindirs_with_mask(pio, smSck, sckMask, sckMask);
    pio_sm_set_pins_with_mask(pio, smI2s, 0, i2sMask);
    pio_sm_set_pindirs_with_mask(pio, smI2s, i2sMask, i2sMask);

    pio_sm_config c = pcm1808_sck_program_get_default_config(offSck);
    sm_config_set_sideset_pins(&c, PIN_SCK);
    sm_config_set_clkdiv_int_frac8(&c, 1, 0);
    pio_sm_init(pio, smSck, offSck, &c);

    c = pcm1808_i2s_program_get_default_config(offI2s);
    sm_config_set_sideset_pins(&c, PIN_BCK);
    sm_config_set_in_pins(&c, PIN_DOUT);
    sm_config_set_in_shift(&c, false, true, 32);     /* shift left, autopush: the first bit in is bit 31 */
    sm_config_set_out_pins(&c, PIN_DIN, 1);
    sm_config_set_out_shift(&c, false, false, 32);   /* shift left, MSB first, and no autopull: the program's `pull noblock` */
    sm_config_set_clkdiv_int_frac8(&c, SCK_SYSCLKS, 0);
    pio_sm_init(pio, smI2s, offI2s + pcm1808_i2s_offset_start, &c);

    dmaData = (uint)dma_claim_unused_channel(true);
    const uint dmaCtl = (uint)dma_claim_unused_channel(true);
    dma_channel_config d = dma_channel_get_default_config(dmaData);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_dreq(&d, pio_get_dreq(pio, smI2s, false));
    channel_config_set_chain_to(&d, dmaCtl);
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(dmaData, &d, ring, &pio->rxf[smI2s], RING_WORDS, false);

    dma_channel_config k = dma_channel_get_default_config(dmaCtl);
    channel_config_set_transfer_data_size(&k, DMA_SIZE_32);
    channel_config_set_read_increment(&k, false);
    channel_config_set_write_increment(&k, false);
    channel_config_set_high_priority(&k, true);
    dma_channel_configure(dmaCtl, &k, &dma_hw->ch[dmaData].al2_write_addr_trig, &ringStart, 1, false);

    dma_channel_start(dmaData);

    /* THE LOOPBACK's DMA: started after pio_sm_init (which empties the FIFOs) and before the machines, so the FIFO holds words 0-3 */
    dacData = (uint)dma_claim_unused_channel(true);
    const uint dacCtl = (uint)dma_claim_unused_channel(true);
    d = dma_channel_get_default_config(dacData);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_dreq(&d, pio_get_dreq(pio, smI2s, true));
    channel_config_set_chain_to(&d, dacCtl);
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(dacData, &d, &pio->txf[smI2s], dac.next, DAC_WORDS, false);
    k = dma_channel_get_default_config(dacCtl);
    channel_config_set_transfer_data_size(&k, DMA_SIZE_32);
    channel_config_set_read_increment(&k, false);
    channel_config_set_write_increment(&k, false);
    channel_config_set_high_priority(&k, true);
    dma_channel_configure(dacCtl, &k, &dma_hw->ch[dacData].al3_read_addr_trig, &dac.next, 1, false);
    dma_channel_start(dacData);

    /* the SYNC line's machine (pcm1808_sync): LRCK in, SYNC out, N - 1 in its FIFO before it starts */
    const uint smSync = 2, offSync = (uint)pio_add_program(pio, &pcm1808_sync_program);
    pio_gpio_init(pio, PIN_SYNC);
    pio_sm_set_pins_with_mask(pio, smSync, 0, 1u << PIN_SYNC);
    pio_sm_set_pindirs_with_mask(pio, smSync, 1u << PIN_SYNC, 1u << PIN_SYNC);
    c = pcm1808_sync_program_get_default_config(offSync);
    sm_config_set_in_pins(&c, PIN_LRCK);
    sm_config_set_set_pins(&c, PIN_SYNC, 1);
    pio_sm_init(pio, smSync, offSync, &c);
    pio_sm_put(pio, smSync, SYNC_FRAMES - 1);

    pio_enable_sm_mask_in_sync(pio, (1u << smSck) | (1u << smI2s) | (1u << smSync));
}

/* Has each pin been seen high, low, or both? Read at the pad, so a clock pin shorted or held by a wrong wire shows up with no
 * scope on the table. The step varies because a fixed one could beat with SCK and read it as a constant. */
static char padWord(uint32_t high, uint32_t low, uint pin) {
    const bool h = (high >> pin) & 1, l = (low >> pin) & 1;
    return h && l ? 'T' : h ? 'H' : 'L';      /* toggling, stuck high, stuck low */
}
static void padScan(uint32_t *high, uint32_t *low) {
    uint32_t h = 0, l = 0;
    for (uint32_t i = 0; i < 10000; i++) {          /* about 10 ms: hundreds of LRCK periods, and USB waits for it */
        const uint32_t g = (uint32_t)gpio_get_all();
        h |= g; l |= ~g;
        for (volatile uint32_t d = i % 23; d; d--) { }
    }
    *high = h; *low = l;
}

#define STATUS_MAX 448
static void sendStatus(void) {
    uint32_t high, low; padScan(&high, &low);
    const uint32_t last = streamLastFrame(&st);
    const int playing = dacReading(&dac, dma_channel_hw_addr(dacData)->read_addr);
    char s[STATUS_MAX];
    const int n = snprintf(s, sizeof s,
        "PSXI ver=%d fs=%s sckhz=%lu bckhz=%lu syskhz=%lu frames=%d ring=%d stream=%d sent=%lu overrun=%lu pads=%c%c%c%c%c raw=%08lx,%08lx"
        " sel=A%d,B%d,U%d selerr=%d frame=%llu syncframes=%lu base=%llu dac=%c level=%d dacreq=%c daclevel=%d dacn=%d\n",
        BLOCK_VERSION, FS_TEXT, (unsigned long)(clock_get_hz(clk_sys) / SCK_SYSCLKS), (unsigned long)(clock_get_hz(clk_sys) / SCK_SYSCLKS / 4),
        (unsigned long)frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS), BLOCK_FRAMES, RING_BLOCKS, st.streaming ? 1 : 0,
        (unsigned long)st.blocksSent, (unsigned long)st.blocksOverrun,
        padWord(high, low, PIN_SCK), padWord(high, low, PIN_BCK), padWord(high, low, PIN_LRCK), padWord(high, low, PIN_DOUT),
        padWord(high, low, PIN_DIN), (unsigned long)ring[last], (unsigned long)ring[last + 1],
        sel[0], sel[1], sel[2], selErr, (unsigned long long)(st.wordsDone / 2), (unsigned long)SYNC_FRAMES,
        /* base: the ADC frame number of the stream's block 0, so the PC numbers every frame it gets as the DAC's tables are
         * numbered; dac / level: the table the DMA reads now; dacreq: a signal asked for and not yet written ('-' none);
         * daclevel: the level the next one will be made at */
        (unsigned long long)st.baseBlock * BLOCK_FRAMES, playing < 0 ? '?' : (char)dac.sig[playing], playing < 0 ? 0 : dac.lev[playing],
        dac.want ? (char)dac.want : '-', dac.level, DAC_FRAMES);
    tud_cdc_write(s, (uint32_t)n);
    tud_cdc_write_flush();
}

static char selPending = 0;
static bool levelPending = false;
static void commands(void) {
    while (tud_cdc_available()) {
        uint8_t c;
        if (tud_cdc_read(&c, 1) != 1) break;
        if (levelPending) { dacSetLevel(&dac, c); levelPending = false; statusDue = true; continue; }   /* any byte: it is the level */
        if (c == 'S' || c == 'P') streamStart(&st, c == 'P');
        else if (c == 'X') { st.streaming = false; statusDue = true; }
        else if (c == 'I') statusDue = true;
        else if (c == DAC_TONE || c == DAC_MULTI_L || c == DAC_MULTI_R || c == DAC_ZERO) { dacRequest(&dac, c); statusDue = true; }
        else if (c == 'v') levelPending = true;
        /* the selectors: 'a', 'b' or 'u' and a console '1'-'8' (video A, video B, the audio); the status line answers */
        else if (c == 'a' || c == 'b' || c == 'u') selPending = c;
        else if (selPending && c >= '0' && c <= '9') { selSet(selPending == 'a' ? 0 : selPending == 'b' ? 1 : 2, c - '0'); selPending = 0; statusDue = true; }
        else selPending = 0;
    }
}

/* DTR off: the port closed. TinyUSB's TX FIFO overwrites itself while DTR is off (cdc_device.c, 0.18), which would tear blocks. */
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    if (!dtr) st.streaming = false;
}

int main(void) {
    set_sys_clock_pll(PLL_VCO_HZ, PLL_DIV1, PLL_DIV2);
#ifdef PICO_SMPS_MODE_PIN
    /* PWM mode "reduces the output ripple considerably at light loads" (Pico 2 datasheet 5.4) at some cost in efficiency, and this
     * rail feeds the ADC's digital side. Set on the datasheet's word: its effect on the noise floor has not been measured. */
    gpio_init(PICO_SMPS_MODE_PIN); gpio_set_dir(PICO_SMPS_MODE_PIN, GPIO_OUT); gpio_put(PICO_SMPS_MODE_PIN, 1);
#endif
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN); gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
    selInit();
    dacInit();                                  /* the sine table, 8,192 sin()s, before the clocks: the DAC starts on zeros */
    dacStart(&dac, dacBuf[0], dacBuf[1]);
    adcClocksStart();
    tusb_init();
    for (;;) {
        tud_task();
        streamPoll(&st, (dma_channel_hw_addr(dmaData)->write_addr - (uint32_t)(uintptr_t)ring) / 4);
        commands();
        dacService(&dac, dacReading(&dac, dma_channel_hw_addr(dacData)->read_addr));
        if (statusDue && tud_cdc_write_available() >= STATUS_MAX) { sendStatus(); statusDue = false; }
        if (st.streaming) streamPump(&st, ring);
#ifdef PICO_DEFAULT_LED_PIN
        gpio_put(PICO_DEFAULT_LED_PIN, st.streaming);
#endif
    }
}
