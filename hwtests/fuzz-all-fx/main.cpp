/* THE FIXED-COST FUZZ HOST (2026-12-18, queue, main's word: "a new host version that hand-built grids opt into"): hwtests/fuzz-all's
 * main.cpp and wrap.s with FZ_FIXED_COST defined - the start code prints fixed-width numbers and always runs the pin's arithmetic, so
 * the host costs the same cycles whatever its flags word (a pin at shift 0 starts the case exactly where the unpinned exe does;
 * tools/pinexe.js, STATUS "A fixed-cost host"). Nothing else differs; the default host's build is byte for byte what it was.
 * Build: node hwtests/build.js fuzz-all-fx; the exe for grids is experiments/fuzz-all/fuzz-all-host-fx.exe (tools/fuzzall.js buildExe { host: 'fx' }). */
#define FZ_FIXED_COST 1
#include "../fuzz-all/main.cpp"
