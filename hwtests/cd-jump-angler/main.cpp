/*
 * cdrom/cd-jump-angler - cd-jump-angle over the disc's radius: one 40-track jump out and in from eight places, 00:10 to
 * 44:28, each at twelve angles over a turn (single speed, 2026-12-18)
 *
 * WHY. On the SCPH-7001 a 2N jump's landing is a once-a-turn swing (~N x 0.1 tracks) over a mean that changes with the place:
 * short 2-4 tracks outward at 00:10, 0.4-1.4 at 13:22, ~4 at 44:28, long at 13:20 in cd-seek-path5 - and that mean is what
 * cd-head's NEW READ rows follow (a candidate with one mean per N traded cd-head against cd-seek-path4/5). Fitting the swing
 * at each place leaves its mean free of the angle: this prints it at eight radii, both directions, so the mean's shape over
 * the disc (smooth, a step, tied to the sled's position?) is read off one program. Everything else is cd-jump-angle's (its
 * main.cpp, JA_CUSTOM tables; each row adds d=<sectors>).
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-angler --disc --settle=600 --frames=40000 --quiet=40000`.
 */
#define JA_MODE 0x20
#define JA_NAME "cd-jump-angler"
#define JA_CUSTOM
/* Eight starts, 40 tracks at each in sectors, and the twelve start points in hundredths of a sector (The X-Files' turn at
 * each start, cdservo.js GEOMETRY). */
#define NB 8
#define NJ 12
static const int BASE[NB] = { 600, 15000, 30000, 60000, 90000, 120000, 160000, 200000 };
static const int DIST[NB] = { 379, 414, 448, 509, 564, 613, 674, 729 };
static const int PH[NB][NJ] = { { 0, 79, 158, 237, 316, 395, 474, 553, 632, 710, 789, 868 },
                                { 0, 86, 173, 259, 345, 432, 518, 604, 690, 777, 863, 949 },
                                { 0, 93, 187, 280, 373, 467, 560, 653, 747, 840, 934, 1027 },
                                { 0, 106, 212, 318, 424, 530, 636, 742, 848, 955, 1061, 1167 },
                                { 0, 117, 235, 352, 470, 587, 704, 822, 939, 1057, 1174, 1291 },
                                { 0, 128, 255, 383, 511, 639, 766, 894, 1022, 1150, 1277, 1405 },
                                { 0, 140, 281, 421, 561, 702, 842, 982, 1123, 1263, 1403, 1544 },
                                { 0, 152, 304, 456, 608, 759, 911, 1063, 1215, 1367, 1519, 1671 } };
#include "../cd-jump-angle/main.cpp"
