# gpu-copy-take2: what is expected, written before any console ran it (2026-12-26, GPU timing 2; exe e5d34552b9af)
From gpu-copy-take on four consoles (copy = fill, a line 3 words, a triangle 4 or more):
- Behind a copy, a fill, a flat rectangle and a sprite: the same column four times. A polygon's or a line's words are ALL taken, into its idle set-up stage (tri 4, quad 5, 30h 6, 25h 7, 3Dh 12, 50h 4), and the
  dot behind it 0 more. The poly-line 1 to 4 (gpu-fifo-cpuover3 has it whole behind a rectangle up to 18 words: 2).
- Behind a triangle and a line: 0 for every polygon and line (cpuover: 16 words behind a quad); dots and rectangles 0 to 2, not known.
- N 0 and 64 alike.
- S rows: 60h at M 64 leaves the GPU waiting (stuck 1), as 62 words of three make 20 rectangles and 2 over; 68h and 00h at 64 not. If 60h at 64 is not stuck, nugget's gpu-nop stands and the ring's count is not understood.
