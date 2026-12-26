/*
 * pico-tas/tasnet.c - THE PICO 2 W PLAYER ON THE HOME NETWORK (2026-11-06). A movie goes to the Pico over WiFi (TCP 3340, tasup.c's upload, tools/picotasup.js),
 * so the Pico can stay by the console on a charger: no BOOTSEL, no USB. As pico-serial's bridge (wifi.c, whose network code this
 * follows), THE NETWORK IS NOT IN THE FIRMWARE: tools/picowifi.ps1 -Tas sends its name and password over USB once, the same
 * commands and the same flash page (256 KB from the end) as the bridge, and the Pico joins at every power-on after. DHCP names it
 * psxtas, and mDNS answers psxtas.local. The board's own LED (on the radio chip) is lit while it is on the network.
 *
 * THE RADIO IS LEFT ALONE WHILE A MOVIE PLAYS (tasnet_task's `playing`, main.c): from the console's first controller read to the
 * movie's end core 0 does not poll the radio or lwIP at all, so nothing but the player runs then - core 1 answers the console in
 * microseconds (main.c) and the radio's code would share the flash cache with it. The radio stays joined meanwhile (the chip
 * keeps the link itself); uploads wait for the movie to end or the console to be switched off.
 *
 * FLASH WRITES (the movie, the network) go through the SDK's flash_safe_execute: core 1 runs the player from flash too, and is
 * paused in RAM for each sector (main.c calls flash_safe_execute_core_init on it). An upload is refused while a movie plays.
 *
 * USB: one serial port named "PSX TAS" (usb_descriptors.c), for the settings (wifi.c's commands: S, P, W, M, F, ?) at any rate,
 * and the 1,200-baud touch that restarts the Pico as its USB drive (a new player without the BOOTSEL button).
 */
#include <string.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/flash.h"
#include "pico/bootrom.h"
#include "hardware/flash.h"
#include "lwip/tcp.h"
#include "lwip/netif.h"
#include "lwip/apps/mdns.h"
#include "tusb.h"
#include "tasnet.h"
#include "tasup.h"
#include "servo.h"

#define HOSTNAME     "psxtas"
#define RETRY_MS     10000
#define JOIN_MS      30000
#define MOVIE_OFFSET 0x100000u               /* main.c's on the W: 1 MB in, past this player */

/* The kept network: wifi.c's page and layout exactly, so picowifi.ps1's commands are the bridge's. */
#define CFG_MAGIC    0x57585350u
#define CFG_OFFSET   (PICO_FLASH_SIZE_BYTES - 0x40000)
typedef struct { uint32_t magic; uint8_t ssidLen, passLen, pad[2]; char ssid[33]; char pass[65]; uint8_t pad2[2]; uint32_t sum; } wifi_cfg;
static wifi_cfg cfg, edit;
static const wifi_cfg *const kept = (const wifi_cfg *)(XIP_BASE + CFG_OFFSET);

enum { W_OFF, W_JOINING, W_UP, W_FAILED };
static int state = W_OFF, failCode = 0;
static bool archUp = false, serversUp = false, mdnsUp = false, isPlaying = false;
static uint32_t joinAt, retryAt, bootselAt = 0;

static uint32_t sumOf(const wifi_cfg *c) {
    const uint8_t *p = (const uint8_t *)c; uint32_t s = 0x811C9DC5u;
    for (size_t i = 0; i < offsetof(wifi_cfg, sum); i++) s = (s ^ p[i]) * 16777619u;
    return s;
}
static bool cfgValid(const wifi_cfg *c) { return c->magic == CFG_MAGIC && c->ssidLen > 0 && c->ssidLen <= 32 && c->passLen <= 64 && c->sum == sumOf(c); }

/* ---- flash, with core 1 paused --------------------------------------------------------------------------------------- */
static uint8_t page[TASUP_SECTOR];
typedef struct { uint32_t offset, len; } flash_job;
static void doErase(void *p) { const flash_job *j = p; flash_range_erase(j->offset, FLASH_SECTOR_SIZE); }
static void doWrite(void *p) {
    const flash_job *j = p;
    flash_range_erase(j->offset, FLASH_SECTOR_SIZE);
    if (j->len) flash_range_program(j->offset, page, (j->len + FLASH_PAGE_SIZE - 1) & ~(FLASH_PAGE_SIZE - 1));
}
static void flashSector(uint32_t offset, const uint8_t *data, uint32_t len) {
    memset(page, 0xFF, sizeof page);
    if (len) memcpy(page, data, len);
    flash_job j = { offset, len };
    flash_safe_execute(doWrite, &j, 1000);
}

static void cfgWrite(const wifi_cfg *c) { flashSector(CFG_OFFSET, (const uint8_t *)c, c ? sizeof *c : 0); }

/* ---- tasup.c's platform ---------------------------------------------------------------------------------------------- */
int tasup_busy(void) { return isPlaying; }
void tasup_invalidate(void) {
    flash_job j = { MOVIE_OFFSET, 0 };
    flash_safe_execute(doErase, &j, 1000);
    tasnet_movie_changed();                                /* the player lets the old movie go now: a pad holding nothing */
}
void tasup_write(uint32_t offset, const uint8_t *data, uint32_t len) { flashSector(MOVIE_OFFSET + offset, data, len); }
uint32_t tasup_verify(uint32_t size) { return tasup_crc32(0, (const uint8_t *)(XIP_BASE + MOVIE_OFFSET), size); }

static void led(bool on) { if (archUp) cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on); }

static void powerMode(void) { if (archUp) cyw43_wifi_pm(&cyw43_state, cfg.pad[0] ? CYW43_PERFORMANCE_PM : CYW43_NONE_PM); }

/* ---- the upload on 3340: one at a time, a newer one replacing it ----------------------------------------------------- */
static struct tcp_pcb *up = NULL;
static tasup_t upload;
static void upDrop(void) {
    if (up) {
        tcp_arg(up, NULL); tcp_recv(up, NULL); tcp_err(up, NULL);
        if (tcp_close(up) != ERR_OK) tcp_abort(up);
        up = NULL;
    }
}
static err_t upRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    if (pcb != up) { if (p) { tcp_recved(pcb, p->tot_len); pbuf_free(p); } return ERR_OK; }
    if (!p) { upDrop(); return ERR_OK; }                   /* the sender closed before the end: no movie (if it had begun) */
    for (struct pbuf *q = p; q && !tasup_result(&upload); q = q->next) tasup_feed(&upload, (const uint8_t *)q->payload, q->len);
    tcp_recved(pcb, p->tot_len); pbuf_free(p);
    const uint32_t r = tasup_result(&upload);
    if (r) {
        tcp_write(pcb, tasup_reply(r), 4, TCP_WRITE_FLAG_COPY); tcp_output(pcb);
        if (r == TU_OKAY) tasnet_movie_changed();         /* the new movie, from its first read */
        upDrop();
    }
    return ERR_OK;
}
static void upErr(void *arg, err_t err) { up = NULL; }
static err_t upAccept(void *arg, struct tcp_pcb *np, err_t err) {
    if (err != ERR_OK || !np) return ERR_VAL;
    upDrop();
    up = np; tasup_reset(&upload);
    tcp_arg(up, NULL); tcp_recv(up, upRecv); tcp_err(up, upErr);
    tcp_nagle_disable(up);
    return ERR_OK;
}
/* ---- the RESET servo on 3337 (servo.c): one command line, one answer line, closed - as the bridge's (pico-serial/wifi.c).
 * Like an upload, it is heard only between movies: the radio is left alone while one plays. */
static err_t servoRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    if (!p) { tcp_close(pcb); return ERR_OK; }
    char s[64]; uint16_t n = pbuf_copy_partial(p, s, sizeof s - 1, 0); s[n] = 0;
    tcp_recved(pcb, p->tot_len); pbuf_free(p);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
    char o[96]; if (!servo_command(s, o, sizeof o - 1)) snprintf(o, sizeof o - 1, "ERR command");
    strcat(o, "\n");
    tcp_write(pcb, o, (u16_t)strlen(o), TCP_WRITE_FLAG_COPY); tcp_output(pcb);
    tcp_recv(pcb, NULL);
    if (tcp_close(pcb) != ERR_OK) tcp_abort(pcb);
    return ERR_OK;
}
static err_t servoAccept(void *arg, struct tcp_pcb *np, err_t err) {
    if (err != ERR_OK || !np) return ERR_VAL;
    tcp_recv(np, servoRecv);
    return ERR_OK;
}
/* ---- the read log on 3341 (main.c's rlog): on connect, "RLOG", the count, the lost count, then the entries, little-endian;
 * closed. Between movies only, as everything here (the radio is left alone while one plays). */
extern uint32_t rlog[]; extern volatile uint32_t rlogN, rlogLost;
static uint32_t logSent;
static err_t logSentCb(void *arg, struct tcp_pcb *pcb, u16_t len) {
    const uint32_t total = 12 + rlogN * 4;
    while (logSent < total && tcp_sndbuf(pcb) > 0) {
        uint32_t n = total - logSent, room = tcp_sndbuf(pcb); if (n > room) n = room; if (n > 4096) n = 4096;
        static uint8_t hdr[12];
        if (logSent < 12) { memcpy(hdr, "RLOG", 4); memcpy(hdr + 4, (const void *)&rlogN, 4); memcpy(hdr + 8, (const void *)&rlogLost, 4); if (n > 12 - logSent) n = 12 - logSent; if (tcp_write(pcb, hdr + logSent, (u16_t)n, TCP_WRITE_FLAG_COPY) != ERR_OK) break; }
        else if (tcp_write(pcb, (const uint8_t *)rlog + (logSent - 12), (u16_t)n, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        logSent += n;
    }
    tcp_output(pcb);
    if (logSent >= total) { tcp_sent(pcb, NULL); if (tcp_close(pcb) != ERR_OK) tcp_abort(pcb); }
    return ERR_OK;
}
static err_t logAccept(void *arg, struct tcp_pcb *np, err_t err) {
    if (err != ERR_OK || !np) return ERR_VAL;
    logSent = 0; tcp_sent(np, logSentCb); logSentCb(NULL, np, 0);
    return ERR_OK;
}
static void listenOn(uint16_t port, tcp_accept_fn fn) {
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb || tcp_bind(pcb, IP_ANY_TYPE, port) != ERR_OK) return;
    struct tcp_pcb *lis = tcp_listen_with_backlog(pcb, 1);
    if (lis) tcp_accept(lis, fn);
}

/* ---- joining (wifi.c's) ---------------------------------------------------------------------------------------------- */
static void join(void) {
    if (!cfgValid(&cfg)) { state = W_OFF; return; }
    if (!archUp) {
        if (cyw43_arch_init()) { state = W_FAILED; failCode = -100; retryAt = to_ms_since_boot(get_absolute_time()) + RETRY_MS; return; }
        cyw43_arch_enable_sta_mode();
        netif_set_hostname(&cyw43_state.netif[CYW43_ITF_STA], HOSTNAME);
        archUp = true;
    }
    cyw43_wifi_leave(&cyw43_state, CYW43_ITF_STA);
    cyw43_arch_wifi_connect_async(cfg.ssid, cfg.passLen ? cfg.pass : NULL, cfg.passLen ? CYW43_AUTH_WPA2_MIXED_PSK : CYW43_AUTH_OPEN);
    state = W_JOINING; joinAt = to_ms_since_boot(get_absolute_time());
}

static void radio(void) {
    if (!archUp) return;
    cyw43_arch_poll();
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    const int ls = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
    if (state == W_JOINING) {
        if (ls == CYW43_LINK_UP) {
            state = W_UP;
            powerMode();
            struct netif *nif = &cyw43_state.netif[CYW43_ITF_STA];
            if (!serversUp) { listenOn(TASUP_PORT, upAccept); listenOn(3337, servoAccept); listenOn(3341, logAccept); serversUp = true; }
            if (!mdnsUp) { mdns_resp_init(); mdns_resp_add_netif(nif, HOSTNAME); mdnsUp = true; }
            else mdns_resp_announce(nif);
        } else if (ls < 0 || now - joinAt > JOIN_MS) { state = W_FAILED; failCode = ls; retryAt = now + RETRY_MS; }
    } else if (state == W_UP) {
        if (ls != CYW43_LINK_UP) { upDrop(); join(); }
    } else if (state == W_FAILED) {
        if ((int32_t)(now - retryAt) >= 0) join();
    }
    led(state == W_UP);
}

/* ---- settings, over USB (wifi.c's commands) -------------------------------------------------------------------------- */
static char line[200]; static uint32_t lineLen = 0;
static void reply(const char *s) { tud_cdc_write_str(s); tud_cdc_write_str("\n"); tud_cdc_write_flush(); }
static int hexTo(const char *h, char *out, int max) {
    int n = 0;
    while (h[0] && h[1]) {
        unsigned v; char t[3] = { h[0], h[1], 0 };
        if (sscanf(t, "%2x", &v) != 1 || n >= max) return -1;
        out[n++] = (char)v; h += 2;
    }
    out[n] = 0;
    return n;
}
static void command(const char *l) {
    { char o[96]; if (servo_command(l, o, sizeof o)) { reply(o); return; } }   /* V / R / K: the RESET servo - over USB even mid-movie */
    /* A PRESS ON DEMAND (2026-12-02). "X" or "X <reads>" holds CROSS (bit 14 of the pad's button word, active low) on port 1 for that many
     * controller reads (default 10, 1-60), then lets go. Nothing is pressed at any other time. Refused while a movie plays.
     * "ERASE MOVIE" removes the movie from flash (tasup_invalidate, as an upload does first), so nothing plays at the next power-on;
     * "MOVIE?" says whether one is there. */
    /* "X" / "X1" the first plug's console (the PSone), "X2" the second plug's (2026-12-02: the 5501-u3, its own pins on the other
     * edge, main.c). Each takes an optional count of reads. */
    if (l[0] == 'X' && (l[1] == 0 || l[1] == ' ' || ((l[1] == '1' || l[1] == '2') && (l[2] == 0 || l[2] == ' ')))) {
        const int console = l[1] == '2' ? 2 : 1; const char *a = l[1] == ' ' ? l + 1 : l[1] ? l + 2 : l + 1;
        int n = 10; if (*a == ' ' && sscanf(a + 1, "%d", &n) != 1) { reply("ERR reads"); return; }
        if (n < 1 || n > 60) { reply("ERR reads (1-60)"); return; }
        if (!tas_press(console, 0x4000, (uint32_t)n)) { reply("ERR a movie is playing"); return; }
        char o[40]; snprintf(o, sizeof o, "OK X%d %d", console, n); reply(o); return;
    }
    if (!strcmp(l, "MOVIE?")) { reply(tas_movie_loaded() ? "MOVIE yes" : "MOVIE none"); return; }
    if (!strcmp(l, "ERASE MOVIE")) {
        if (isPlaying) { reply("ERR a movie is playing"); return; }
        tasup_invalidate(); reply("OK erased"); return;
    }
    if (l[0] == 'S' && l[1] == ' ') { const int n = hexTo(l + 2, edit.ssid, 32); if (n <= 0) { reply("ERR name"); return; } edit.ssidLen = (uint8_t)n; reply("OK"); }
    else if (l[0] == 'P') { const int n = l[1] == ' ' ? hexTo(l + 2, edit.pass, 64) : 0; if (n < 0 || (n > 0 && n < 8)) { reply("ERR password"); return; } edit.passLen = (uint8_t)n; if (!n) edit.pass[0] = 0; reply("OK"); }
    else if (l[0] == 'W') {
        if (!edit.ssidLen) { reply("ERR no name"); return; }
        if (isPlaying) { reply("ERR a movie is playing"); return; }
        edit.pad[0] = cfg.pad[0];
        edit.magic = CFG_MAGIC; edit.sum = sumOf(&edit);
        cfgWrite(&edit);
        memcpy(&cfg, &edit, sizeof cfg);
        memset(&edit, 0, sizeof edit);
        upDrop(); join();
        reply(cfgValid(kept) ? "OK" : "ERR flash");
    }
    else if (l[0] == 'M' && l[1] == ' ' && (l[2] == '0' || l[2] == '1')) {
        if (!cfgValid(&cfg)) { reply("ERR no network"); return; }
        if (isPlaying) { reply("ERR a movie is playing"); return; }
        cfg.pad[0] = (uint8_t)(l[2] - '0'); cfg.sum = sumOf(&cfg);
        cfgWrite(&cfg); powerMode();
        reply(cfgValid(kept) ? "OK" : "ERR flash");
    }
    else if (l[0] == 'F') {
        if (isPlaying) { reply("ERR a movie is playing"); return; }
        cfgWrite(NULL); memset(&cfg, 0, sizeof cfg); upDrop(); if (archUp) cyw43_wifi_leave(&cyw43_state, CYW43_ITF_STA); state = W_OFF; led(false); reply("OK");
    }
    else if (l[0] == '?') {
        char s[160], st[24];
        if (state == W_FAILED) snprintf(st, sizeof st, "failed:%d", failCode);
        else snprintf(st, sizeof st, "%s", state == W_UP ? "up" : state == W_JOINING ? "joining" : "off");
        int32_t rssi = 0; if (state == W_UP && !isPlaying) cyw43_wifi_get_rssi(&cyw43_state, &rssi);
        snprintf(s, sizeof s, "%s %s %d %s %s", st, state == W_UP ? ip4addr_ntoa(netif_ip4_addr(&cyw43_state.netif[CYW43_ITF_STA])) : "-",
                 (int)rssi, cfg.pad[0] ? "save" : "fast", cfgValid(&cfg) ? cfg.ssid : "-");
        reply(s);
    }
    else reply("ERR command");
}

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *lc) {
    if (lc->bit_rate == 1200) bootselAt = to_ms_since_boot(get_absolute_time()) + 100;   /* the touch: a USB drive in 100 ms */
}

/* ---- core 0's turn ---------------------------------------------------------------------------------------------------- */
void tasnet_init(void) {
    tusb_init();
    if (cfgValid(kept)) { memcpy(&cfg, kept, sizeof cfg); join(); }
}

void tasnet_task(bool playing) {
    isPlaying = playing;
    tud_task();
    while (tud_cdc_available()) {
        uint8_t c; if (tud_cdc_read(&c, 1) != 1) break;
        if (c == '\r') continue;
        if (c == '\n') { line[lineLen] = 0; if (lineLen) command(line); lineLen = 0; continue; }
        if (lineLen < sizeof line - 1) line[lineLen++] = (char)c;
    }
    if (bootselAt && (int32_t)(to_ms_since_boot(get_absolute_time()) - bootselAt) >= 0) reset_usb_boot(0, 0);
    if (!playing) radio();
}

bool tasnet_up(void) { return state == W_UP; }
