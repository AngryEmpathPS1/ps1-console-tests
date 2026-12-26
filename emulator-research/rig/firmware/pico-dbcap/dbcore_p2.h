/* pico-dbcap/dbcore_p2.h - THE CORE'S SECOND INSTANCE (2026-11-23; two DB-25s on one Pico, main2.c). dbcore.c keeps all its state in file-scope statics, so the second port is the same file compiled a
 * second time with every public name prefixed p2_ (dbcore_p2.c includes this, then dbcore.c). The glue reaches either through a table of function pointers (main2.c). Nothing in dbcore.c changes. */
#ifndef DBCORE_P2_H
#define DBCORE_P2_H
#define dbcap_init p2_dbcap_init
#define dbcap_stb p2_dbcap_stb
#define dbcap_ack p2_dbcap_ack
#define dbcap_rearm p2_dbcap_rearm
#define dbcap_pop p2_dbcap_pop
#define dbcap_set_clock p2_dbcap_set_clock
#define dbcap_ack_ts p2_dbcap_ack_ts
#define dbcap_txq_push p2_dbcap_txq_push
#define dbcap_txq_space p2_dbcap_txq_space
#define dbcap_txq_fill p2_dbcap_txq_fill
#define dbcap_txq_clear p2_dbcap_txq_clear
#define dbcap_feed_state p2_dbcap_feed_state
#define dbcap_feed_present p2_dbcap_feed_present
#define dbcap_data p2_dbcap_data
#define dbcap_feed_done p2_dbcap_feed_done
#define dbcap_feed_abort p2_dbcap_feed_abort
#define dbcap_set_probe p2_dbcap_set_probe
#define dbcap_set_listen_only p2_dbcap_set_listen_only
#define dbcap_ack_ts3 p2_dbcap_ack_ts3
#define dbcap_stat p2_dbcap_stat
#endif
