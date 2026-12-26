/*
 * pico-serial's WiFi side (2026-11-02; the Pico 2 W only, PSX_WIFI) - the bridge on the home network, as tools/serialbridge.ps1
 * makes it on a PC: the console's serial port byte for byte on TCP 3335 to one client at a time (a newer client replaces the one
 * before it: a killed psxlink's connection may never say it closed), what the console sends with nobody connected kept (64 KB,
 * then dropped, as serialbridge keeps 1 MB) for the next client, and a rate on 3336 (its number in ASCII; one byte back, 1 done,
 * 0 refused). So tools/psxlink.js and consolerun.js reach a console at the Pico's address where they took 127.0.0.1, and no PC
 * holds a COM port for it. The USB port goes on working beside it (main.c); link mode is USB only.
 *
 * THE NETWORK IS NOT IN THE FIRMWARE. tools/picowifi.ps1 sends its name and password over USB (the port opened at WIFI_CFG_BAUD,
 * one command a line, below) and they are kept in the flash's last sector: the same .uf2 serves any network, and no password is
 * in a file, a build or the repository. At power-on the bridge joins the kept network, and again whenever the link drops; DHCP
 * gives its name as psxbridge and mDNS answers psxbridge.local. The LED (on the radio chip) is lit while it is on the network,
 * and blinks off at traffic.
 *
 * FLOW: the network's bytes wait in lwIP's own pbufs and are acknowledged to the sender (tcp_recved) only as they go out of the
 * UART, so a 1.3 MB Unirom upload at 115,200 baud is paced by TCP's window and nothing is dropped.
 *
 * NOTHING GUARDS 3335: Unirom runs what it is sent, so anyone on the network can run code on the console. A home network only.
 *
 * Settings commands (ASCII lines; each answered with one line): S <hex> the network's name, P <hex> its password (empty = an
 * open network), W keep them and join, M 0 / M 1 the radio always awake / power saving (powerMode), F forget the network, ? the
 * state: "<state> <address> <rssi> <fast|save> <name>" (the password never comes back), state off / joining / up / failed:<status>.
 */
#include <string.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "lwip/tcp.h"
#include "lwip/netif.h"
#include "lwip/apps/mdns.h"
#include "tusb.h"
#include "wifi.h"
#include "servo.h"

#define BR_UART      uart0       /* main.c's */
void bridge_rate(uint32_t rate);                          /* main.c */
#define PORT_DATA    3335
#define PORT_RATE    3336
#define PORT_SERVO   3337   /* the RESET servo's commands (servo.c), a line each, answered with a line */
#define HOSTNAME     "psxbridge"
#define RETRY_MS     10000       /* after a failed join */
#define JOIN_MS      30000       /* a join that has not come up by then has failed */

/* The kept network: one flash page, 256 KB from the end. NOT the last sector: picotool's .uf2 for the RP2350 ends with one block
 * at 10FFFF00h (family E48BFF57h, the bootrom erratum RP2350-E10's workaround), which on the Pico 2 W's 4 MB flash wraps to the
 * last sector, so every new firmware erased the network kept there (2026-11-02: a reflash, then "no network kept"). */
#define CFG_MAGIC    0x57585350u /* 'PSXW' */
#define CFG_OFFSET   (PICO_FLASH_SIZE_BYTES - 0x40000)
typedef struct { uint32_t magic; uint8_t ssidLen, passLen, pad[2]; char ssid[33]; char pass[65]; uint8_t pad2[2]; uint32_t sum; } wifi_cfg;
static wifi_cfg cfg, edit;
static const wifi_cfg *const kept = (const wifi_cfg *)(XIP_BASE + CFG_OFFSET);

enum { W_OFF, W_JOINING, W_UP, W_FAILED };
static int state = W_OFF, failCode = 0;
static bool archUp = false, serversUp = false, mdnsUp = false;
static uint32_t joinAt, retryAt;

static struct tcp_pcb *cli = NULL;
static struct pbuf *rxq = NULL;                      /* the network's bytes, not yet out of the UART */
static uint8_t stg[256]; static uint32_t stgLen = 0, stgPos = 0;
/* The console's bytes on their way out: sent once 512 are here or the oldest has waited 2 ms (one packet, not one a loop turn: a
 * packet a few bytes long each turn ran the send queue dry), and with nobody connected kept for the next client. */
static uint8_t backlog[65536]; static uint32_t blLen = 0, blOff = 0, blSince = 0;
#define SEND_AT_BYTES 512
#define SEND_AT_US    2000

static uint32_t sumOf(const wifi_cfg *c) {
    const uint8_t *p = (const uint8_t *)c; uint32_t s = 0x811C9DC5u;
    for (size_t i = 0; i < offsetof(wifi_cfg, sum); i++) s = (s ^ p[i]) * 16777619u;
    return s;
}
static bool cfgValid(const wifi_cfg *c) { return c->magic == CFG_MAGIC && c->ssidLen > 0 && c->ssidLen <= 32 && c->passLen <= 64 && c->sum == sumOf(c); }

static void flashWrite(const wifi_cfg *c) {
    static uint8_t page[FLASH_PAGE_SIZE];
    memset(page, 0xFF, sizeof page);
    if (c) memcpy(page, c, sizeof *c);
    const uint32_t ints = save_and_disable_interrupts();   /* core 1 is not running: nothing else reads the flash meanwhile */
    flash_range_erase(CFG_OFFSET, FLASH_SECTOR_SIZE);
    if (c) flash_range_program(CFG_OFFSET, page, FLASH_PAGE_SIZE);
    restore_interrupts(ints);
}

static void led(bool on) { if (archUp) cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on); }

/* The radio's power: cfg.pad[0] 0 = always awake (an idle ping 3 ms), 1 = the SDK's default saving (CYW43_PERFORMANCE_PM: awake
 * 200 ms after any traffic, then asleep between beacons - an idle bridge answered in 39-123 ms, a busy one in 4-6). Saving is for a
 * bridge powered from the console's serial pin 2 (3.5 V through a filter coil of unknown rating: measure before relying on it). */
static void powerMode(void) {
    if (archUp) cyw43_wifi_pm(&cyw43_state, cfg.pad[0] ? CYW43_PERFORMANCE_PM : CYW43_NONE_PM);
}

/* ---- the client on 3335 ---------------------------------------------------------------------------------------------- */
static void dropClient(void) {
    if (cli) {
        tcp_arg(cli, NULL); tcp_recv(cli, NULL); tcp_err(cli, NULL);
        if (tcp_close(cli) != ERR_OK) tcp_abort(cli);
        cli = NULL;
    }
    if (rxq) { pbuf_free(rxq); rxq = NULL; }
    stgLen = stgPos = 0;
}
static err_t onRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    if (pcb != cli) { if (p) { tcp_recved(pcb, p->tot_len); pbuf_free(p); } return ERR_OK; }
    if (!p) { dropClient(); return ERR_OK; }              /* the client closed */
    if (rxq) pbuf_cat(rxq, p); else rxq = p;               /* acknowledged as it leaves the UART (wifi_to_console) */
    return ERR_OK;
}
static void onErr(void *arg, err_t err) { cli = NULL; if (rxq) { pbuf_free(rxq); rxq = NULL; } stgLen = stgPos = 0; }   /* lwIP has freed the pcb */
static err_t onAccept(void *arg, struct tcp_pcb *np, err_t err) {
    if (err != ERR_OK || !np) return ERR_VAL;
    dropClient();                                          /* the newer client wins */
    cli = np;
    tcp_arg(cli, NULL); tcp_recv(cli, onRecv); tcp_err(cli, onErr);
    tcp_nagle_disable(cli);                                /* what the console said meanwhile, not yet sent, goes first (wifi_task) */
    return ERR_OK;
}

/* ---- the rate on 3336 ------------------------------------------------------------------------------------------------- */
static err_t rateRecv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    if (!p) { tcp_close(pcb); return ERR_OK; }
    char s[16]; const uint16_t n = pbuf_copy_partial(p, s, sizeof s - 1, 0); s[n] = 0;
    tcp_recved(pcb, p->tot_len); pbuf_free(p);
    char *end; const unsigned long r = strtoul(s, &end, 10);
    const uint8_t ok = end != s && r >= 300 && r <= 4000000;
    if (ok) bridge_rate((uint32_t)r);                       /* main.c: after what the UART still has to send (uarttx.h) */
    tcp_write(pcb, &ok, 1, TCP_WRITE_FLAG_COPY); tcp_output(pcb);
    tcp_recv(pcb, NULL);
    if (tcp_close(pcb) != ERR_OK) tcp_abort(pcb);
    return ERR_OK;
}
static err_t rateAccept(void *arg, struct tcp_pcb *np, err_t err) {
    if (err != ERR_OK || !np) return ERR_VAL;
    tcp_recv(np, rateRecv);
    return ERR_OK;
}

/* ---- the RESET servo on 3337 (servo.c): one command line, one answer line, closed ----------------------------------- */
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

static struct tcp_pcb *listenOn(uint16_t port, tcp_accept_fn fn) {
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb || tcp_bind(pcb, IP_ANY_TYPE, port) != ERR_OK) return NULL;
    struct tcp_pcb *lis = tcp_listen_with_backlog(pcb, 1);
    if (lis) tcp_accept(lis, fn);
    return lis;
}

/* ---- joining ---------------------------------------------------------------------------------------------------------- */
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

void wifi_init(void) {
    if (cfgValid(kept)) { memcpy(&cfg, kept, sizeof cfg); join(); }
}

void wifi_task(bool traffic) {
    if (!archUp) return;
    cyw43_arch_poll();
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    const int ls = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
    if (state == W_JOINING) {
        if (ls == CYW43_LINK_UP) {
            state = W_UP;
            powerMode();
            struct netif *nif = &cyw43_state.netif[CYW43_ITF_STA];
            if (!serversUp) { listenOn(PORT_DATA, onAccept); listenOn(PORT_RATE, rateAccept); listenOn(PORT_SERVO, servoAccept); serversUp = true; }
            if (!mdnsUp) { mdns_resp_init(); mdns_resp_add_netif(nif, HOSTNAME); mdnsUp = true; }
            else mdns_resp_announce(nif);
        } else if (ls < 0 || now - joinAt > JOIN_MS) { state = W_FAILED; failCode = ls; retryAt = now + RETRY_MS; }
    } else if (state == W_UP) {
        if (ls != CYW43_LINK_UP) { dropClient(); join(); }    /* the network went: join again */
    } else if (state == W_FAILED) {
        if ((int32_t)(now - retryAt) >= 0) join();
    }
    /* the console's bytes to the client: a packet's worth, or the oldest 2 ms old (and what it said with nobody connected) */
    if (cli && blOff < blLen && (blLen - blOff >= SEND_AT_BYTES || time_us_32() - blSince >= SEND_AT_US)) {
        uint32_t n = blLen - blOff; const uint32_t room = tcp_sndbuf(cli); if (n > room) n = room; if (n > 0xFFFF) n = 0xFFFF;
        if (n && tcp_write(cli, backlog + blOff, (u16_t)n, TCP_WRITE_FLAG_COPY) == ERR_OK) { blOff += n; tcp_output(cli); }
        if (blOff >= blLen) blOff = blLen = 0;
    }
    led(state == W_UP && !traffic);
}

bool wifi_client(void) { return cli != NULL; }

uint32_t wifi_room(void) {
    if (state == W_OFF) return 0xFFFFFFFFu;                /* no network kept: the USB side alone decides */
    if (cli) return sizeof backlog - blLen;                 /* a client: wait for it rather than drop (the ring holds 4,096 more) */
    return 0xFFFFFFFFu;                                     /* nobody: kept until it is full, then dropped, as serialbridge does */
}

void wifi_from_console(const uint8_t *b, uint32_t n) {
    if (state == W_OFF || !n) return;
    if (blOff > 0 && blOff == blLen) blOff = blLen = 0;
    if (blLen + n > sizeof backlog && blOff > 0) { memmove(backlog, backlog + blOff, blLen - blOff); blLen -= blOff; blOff = 0; }
    if (blLen + n > sizeof backlog) return;
    if (blLen == blOff) blSince = time_us_32();             /* the oldest unsent byte's moment */
    memcpy(backlog + blLen, b, n); blLen += n;
}

int wifi_to_console(void) {
    if (stgPos < stgLen) return stg[stgPos++];
    if (!rxq || !cli) return -1;
    const uint16_t n = pbuf_copy_partial(rxq, stg, (u16_t)(rxq->tot_len < sizeof stg ? rxq->tot_len : sizeof stg), 0);
    rxq = pbuf_free_header(rxq, n);
    tcp_recved(cli, n);
    stgLen = n; stgPos = 0;
    return stgLen ? stg[stgPos++] : -1;
}

/* ---- settings, over USB ----------------------------------------------------------------------------------------------- */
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
    { char o[96]; if (servo_command(l, o, sizeof o)) { reply(o); return; } }   /* V / R / K: the RESET servo */
    if (l[0] == 'S' && l[1] == ' ') { const int n = hexTo(l + 2, edit.ssid, 32); if (n <= 0) { reply("ERR name"); return; } edit.ssidLen = (uint8_t)n; reply("OK"); }
    else if (l[0] == 'P') { const int n = l[1] == ' ' ? hexTo(l + 2, edit.pass, 64) : 0; if (n < 0 || (n > 0 && n < 8)) { reply("ERR password"); return; } edit.passLen = (uint8_t)n; if (!n) edit.pass[0] = 0; reply("OK"); }
    else if (l[0] == 'W') {
        if (!edit.ssidLen) { reply("ERR no name"); return; }
        edit.pad[0] = cfg.pad[0];                          /* a new network keeps the power setting */
        edit.magic = CFG_MAGIC; edit.sum = sumOf(&edit);
        flashWrite(&edit);
        memcpy(&cfg, &edit, sizeof cfg);
        memset(&edit, 0, sizeof edit);
        dropClient(); join();
        reply(cfgValid(kept) ? "OK" : "ERR flash");
    }
    else if (l[0] == 'M' && l[1] == ' ' && (l[2] == '0' || l[2] == '1')) {
        if (!cfgValid(&cfg)) { reply("ERR no network"); return; }
        cfg.pad[0] = (uint8_t)(l[2] - '0'); cfg.sum = sumOf(&cfg);
        flashWrite(&cfg); powerMode();
        reply(cfgValid(kept) ? "OK" : "ERR flash");
    }
    else if (l[0] == 'F') { flashWrite(NULL); memset(&cfg, 0, sizeof cfg); dropClient(); if (archUp) cyw43_wifi_leave(&cyw43_state, CYW43_ITF_STA); state = W_OFF; led(false); reply("OK"); }
    else if (l[0] == '?') {
        char s[160], st[24];
        if (state == W_FAILED) snprintf(st, sizeof st, "failed:%d", failCode);
        else snprintf(st, sizeof st, "%s", state == W_UP ? "up" : state == W_JOINING ? "joining" : "off");
        int32_t rssi = 0; if (state == W_UP) cyw43_wifi_get_rssi(&cyw43_state, &rssi);
        snprintf(s, sizeof s, "%s %s %d %s %s", st, state == W_UP ? ip4addr_ntoa(netif_ip4_addr(&cyw43_state.netif[CYW43_ITF_STA])) : "-",
                 (int)rssi, cfg.pad[0] ? "save" : "fast", cfgValid(&cfg) ? cfg.ssid : "-");
        reply(s);
    }
    else reply("ERR command");
}
void wifi_cfg_byte(uint8_t c) {
    if (c == '\r') return;
    if (c == '\n') { line[lineLen] = 0; if (lineLen) command(line); lineLen = 0; return; }
    if (lineLen < sizeof line - 1) line[lineLen++] = (char)c;
}
