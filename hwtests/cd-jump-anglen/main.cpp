/*
 * cdrom/cd-jump-anglen - cd-jump-angle over the jump's size: 20, 40 and 64-track jumps out and in from 00:10 and 44:28,
 * each at twelve angles over a turn (single speed, 2026-12-18)
 *
 * WHY. cd-jump-angle / -2x (the SCPH-7001) found a 2N jump's landing swinging once a turn, the same phase out and in,
 * smaller at 2X - the shape of a force on the tracking actuator (the eccentric track it was holding the lens on) acting
 * once tracking lets go for the jump. Two ways it can act: on the jump's kick and brake (the error grows with N, 1 : 2 :
 * 3.2 here), or on the catch at its end (the same at every N). And the count changes signal below N 16 (COUT, not MIRR):
 * a 20-track jump (N 10) shows whether that matters. Everything else is cd-jump-angle's (its main.cpp, JA_CUSTOM tables;
 * each row adds d=<sectors>).
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-anglen --disc --settle=600 --frames=30000 --quiet=40000`.
 */
#define JA_MODE 0x20
#define JA_NAME "cd-jump-anglen"
#define JA_CUSTOM
/* Two starts, each three times: 20 / 40 / 64 tracks in sectors at The X-Files' 9.47 and 18.23 sectors a turn (cdservo.js
 * GEOMETRY), and the twelve start points in hundredths of a sector. */
#define NB 6
#define NJ 12
static const int BASE[NB] = { 600, 600, 600, 200000, 200000, 200000 };
static const int DIST[NB] = { 189, 379, 606, 365, 729, 1167 };
static const int PH[NB][NJ] = { { 0, 79, 158, 237, 316, 395, 474, 553, 632, 710, 789, 868 },
                                { 0, 79, 158, 237, 316, 395, 474, 553, 632, 710, 789, 868 },
                                { 0, 79, 158, 237, 316, 395, 474, 553, 632, 710, 789, 868 },
                                { 0, 152, 304, 456, 608, 759, 911, 1063, 1215, 1367, 1519, 1671 },
                                { 0, 152, 304, 456, 608, 759, 911, 1063, 1215, 1367, 1519, 1671 },
                                { 0, 152, 304, 456, 608, 759, 911, 1063, 1215, 1367, 1519, 1671 } };
#include "../cd-jump-angle/main.cpp"
