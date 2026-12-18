/*
 * cdrom/cd-jump-angle2x - cd-jump-angle at double speed (Setmode A0h): the same 40-track jumps out and in from three
 * places at twelve angles over a turn, the disc spinning twice as fast (2026-12-18)
 *
 * WHY. cd-jump-angle (the SCPH-7001 x2) found a 2N jump's landing swinging 2-3 tracks once a turn, the same phase out
 * and in - an off-centre disc's shape. If the swing comes from the disc's radial motion at the jump's end, its size
 * follows the spin (twice the speed at 2X); if it is the disc's offset alone, it stays. Everything else is
 * cd-jump-angle's (its main.cpp, built with JA_MODE A0h).
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-angle2x --disc --settle=600 --frames=18000 --quiet=6000`.
 */
#define JA_MODE 0xA0
#define JA_NAME "cd-jump-angle2x"
#include "../cd-jump-angle/main.cpp"
