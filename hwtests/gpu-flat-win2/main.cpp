/*
 * gpu/gpu-flat-win2 - FLAT OPAQUE POLYGONS AT 2-CYCLE STARTS IN THE VERTICAL BLANKING (gpu-flat-win1's shapes; WIN7) (the GPU session, 2026-12-03; PATH-TO-ACCURATE #3): what the display
 * costs a polygon that only writes - no texel, no fill. This core still charges flat polygons the averaged run-on (scanPos), where textured
 * cached ones walk the windows since land_polywrite (v0.377.395). Triangles 32 x 16, 64 x 16, 128 x 16, 16 x 32 and quads 32 x 16, 64 x 16,
 * 128 x 8, each behind its twin, 1,077 starts 2 cycles apart on shown lines. A map: no row held back. See ../gpu-tq-pair1/main.cpp (WIN6, WIN,
 * ONE, PACK).
 */
#define PACK 1
#define ONE 1
#define WIN 1
#define WIN7 1
#define NJ 1077
#define STEP 2u
#define TEST_NAME "gpu/gpu-flat-win2"
#include "../gpu-tq-pair1/main.cpp"
