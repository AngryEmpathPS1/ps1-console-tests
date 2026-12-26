# GPU: drawing

What the PlayStation's GPU draws, pixel by pixel, and how long it takes: polygons, lines, rectangles, sprites, fills and copies, the command FIFO, GPUSTAT's ready bits, uploads and downloads, resets, and the differences between the models. Everything here was measured on real consoles with test programs. [Screen timing](time.md) and the [MDEC](dma.md) have chapters of their own.

Each finding names its tests (`hwtests/<name>`) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 1 to 60 keep the numbers they had on 2026-11-19; those that belong to another chapter are listed under "Moved to other chapters", with a link to where they stand now. Findings from 61 on are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names the public logs of the same test that a finding does not use, and why.

`gpu.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js gpu` opens the logs again and checks every number.

**Who checked what.** An AI wrote this chapter from the logs. A second AI, which got the logs and the text but not the reasons, worked the findings out again with its own programs. Its first round covered 47 of them, its second the rest but for parts of 73 and 83, some slopes at a drawing area's edge (60, 62) and the explanation in 14. It confirms the timing laws and the pixel rules. What it found wrong is changed and marked "Corrected". After that the writer compared every finding with its test's source. Then four more readers, who had never seen this chapter, worked out all 78 findings once more from the logs, about 20 each. They found a real fault in 6, 13, 11 and 12 of them, 42 in all: most often something true of the shapes measured was told as a rule for all, a count included a log that didn't belong, or a reason was wrong. All the pixel rules held, and most of the timing laws; the faults there are in 25, 58, 71, 75 and 80. All 42 are corrected: 10, 13, 19, 20, 22, 25, 28, 29, 31, 32, 35, 36, 38, 49 to 54, 58 to 62, 70 to 78, 80 to 82, 84, 85, 87, 89, 92 and 93. Where a rule was wrong, a line "Corrected" says what stood there; a wrong count or a wrong log has no such line. The same four readers then read the corrections and still found something in 27 findings, mostly in wording or in one number: 2, 10, 13, 19, 20, 22, 25, 28, 29, 31, 32, 51, 52, 54, 59 to 62, 64, 74, 77, 78, 80, 81, 85, 87 and 88. The other 51 they let stand. One of the four then read those 27 texts against the logs once more and signed all but 10 and 29. These two now have its own text. A further reader, who had never seen this chapter, then worked them out again: 29 stands, and in 10 two numbers of the table lacked the logs that read otherwise. Those are in now. It didn't run the program counts of 61 and 62; the reader of 56 to 75 had done that. No human has checked the numbers one by one. `check.js` does that by machine, but it can't judge a sentence.

## What an emulator should do

1. **Know three GPUs.** Old (SCPH-1000, some 1001), new, and the PSone's. They differ in fills, sprite flips, modulation and in all drawing times. (1, 2, 68)
2. **Coverage:** left and top edges in, right and bottom out; walk every triangle from its leftmost vertex. (62)
3. **Colours and texture coordinates:** 12 fraction bits, plus a half, stepped from the leftmost vertex. (63)
4. **Dither** shaded and modulated polygons and all lines, never rectangles or raw textures; after the modulation, before the cut to 5 bits. (64)
5. **Rectangles read texels in pairs** from their first column. It shows when U starts odd. (67)
6. **Palette copy:** load it when the address changes or when 8 bits follow 4, not at every primitive. An 8-bit palette that a 4-bit one replaced costs only 16 entries. (70, 38)
7. **FIFO of 16 words that doesn't stop the CPU.** Behind a rectangle, a fill or a copy two words more are taken out at once, behind a quad none. Words past that overwrite old ones. (17, 49)
8. **Bit 28 is the queue, bit 26 the drawing.** A polygon or a line keeps bit 28 clear during its set-up, a quad during its first half. (83, 11, 25)
9. **Rectangles, new GPU:** a row costs max(4.5, 4 + W/4, 2 + W/2) cycles, semi 7 + W/2 + 3.5 for each 16 pixels. (71, 72)
10. **Triangles, new GPU:** set-up by the first edge and the first attribute's steps, then 2 cycles a row and half a cycle a pixel (flat) or one (shaded, textured), counted from the row before's first pixel. A quad's second half pays no set-up, but narrow quads take longer than that says. (11, 74, 22, 25)
11. **A cache line's fetch** takes 8 cycles on the new GPU, where it also waits for writes that came before it, and 13 on the old. Triangles pay 8.4 to 12.7 in all on the new GPU, 11 to 17 on the old. The texture cache is emptied by a page change, a change between 4 bits and more, a copy, an upload, a download and GP0(01h). (77, 78, 92)
12. **Fills, new GPU:** 16 + H * (5 + W/16), W/16 rounded up; old GPU 10 + H * (7 + W/16). **Copies:** in blocks of 128 pixels, with a law for each GPU. (73, 75, 32, 33)
13. **Old GPU:** its own, simpler laws. Semi-transparency costs three times a flat pixel, the picture costs nothing. (75, 26, 40)
14. **Nothing visible still costs:** a cycle a row outside the area, 13 more for each gradient of a polygon without area. In 480i skipped rows are free (on the old GPU only a fill was timed). (53, 54, 57, 52)
15. **GP1(01h) cuts a running drawing.** On the new GPU bit 26 needs up to 128 cycles to come back, on the old none. Use DMA2 blocks of 16 words: larger ones lose words both ways. (16, 84, 89, 90)


## Contents

- **What an emulator should do**
- **Conventions**
- **The GPUs**
  - 1: GP1(10h) index 07h tells the old GPU from the new
  - 2: What a program can see of the difference
  - 15: What GP1(10h) leaves in GPUREAD
  - 88: GPUSTAT shows GP1(08h) directly, and GP0(E3h) and (E4h) keep one more Y bit on the new GPU
  - 87: GP1(0Bh) can stop the new GPU, and GP1(0Bh) = 0 starts it again
- **What is drawn, pixel for pixel**
  - 61: One set of rules gives every pixel of 2,048 random programs
  - 62: Which pixels a triangle covers
  - 63: Colours and texture coordinates: 12 fraction bits, from the leftmost vertex
  - 64: Dithering: what gets it, and where in the sum
  - 65: Texel times colour, blending and the mask bit
  - 66: Lines
  - 67: A rectangle reads its texels in pairs from its first column
  - 68: A fill rounds its X differently on the three GPUs
  - 69: The mask bits act on copies and uploads, not on fills
- **Commands, the FIFO and GPUSTAT**
  - 10: When GPUSTAT bits 28 and 26 come back after a small command
  - 12: A GP0(A0h) upload's words
  - 13: GPUSTAT bit 27 after GP0(C0h)
  - 14: Reading GPUREAD before bit 27 is set takes nothing
  - 17: A full FIFO doesn't stop the CPU. New words overwrite old ones
  - 49: A linked list overruns the FIFO in the same way
  - 50: GPUSTAT bit 25 with GP1(04h) = 1 falls when 9 words are counted
  - 51: A quad's own words stay in the FIFO during its first half
  - 81: Words stored back to back finish 4 to 7 cycles later than spaced words
  - 82: A polygon or line stored right behind an upload loses its first parameter
  - 85: New GPU: polling GPUSTAT doesn't slow a drawing, and when GP0(E1h) shows
  - 83: While one drawing runs, bit 28 says whether another one waits
- **How long drawing takes**
  - 71: New GPU: a flat rectangle
  - 72: New GPU: semi-transparent and mask-checked drawing without a texture
  - 73: New GPU: fills, and what GP0(03h) does
  - 18: GP0(03h) slows later drawing, on the new GPU only
  - 35: Fills
  - 23: Rectangles by shape, new against old
  - 11: A polygon's set-up: bit 28 stays clear for a time given by its first edge
  - 74: New GPU: a triangle's rows, one after another, with a writer behind
  - 21: Triangles: the four basic sizes
  - 22: A sloped left edge costs time, a sloped right edge does not
  - 75: Old GPU: simpler laws, exact for nearly every shape
  - 76: New GPU: lines
  - 36: Line cost by slope
  - 37: A line's set-up
  - 32: New GPU: a VRAM to VRAM copy, by width
  - 33: Old GPU: a copy's row
  - 34: A copy with the mask check on costs more
  - 24: Big drawings, old against new
  - 25: A quad's second half hides its set-up under the first half's drawing
  - 80: When a textured quad's bit 28 comes back, and how much its join hides (SCPH-7001 and 101)
  - 20: The cost of one primitive in a linked list
  - 55: The smallest rectangles cost a list node, not their drawing
- **Drawing that shows nothing**
  - 53: A triangle's rows outside the drawing area: 1 cycle each, and which ones are paid
  - 54: Left of the drawing area, the width is paid once a triangle
  - 60: A primitive cut by the left edge pays for the hidden part once
  - 57: A polygon without area draws nothing and pays 13 cycles more for each gradient
  - 58: A line outside the area walks like a triangle
  - 52: In 480i with GP0(E1h) bit 10 clear, a drawing pays only for the rows it writes
- **Textures, palettes and blending: what they cost**
  - 59: A sprite whose texels are all in the cache
  - 56: An undrawn texel costs less, but by how much depends on the cache
  - 77: A sprite that has to fetch its texels
  - 78: What a cache fill costs a triangle
  - 39: Big textured drawings
  - 70: When the palette is loaded again, and what it costs
  - 38: Palette loads in a row of sprites
  - 40: Semi-transparent textured drawings
  - 79: Which texels make a semi or mask-checked draw dear (one SCPH-5501)
  - 93: A semi-transparent sprite that fetches its texels
  - 92: What makes the GPU forget its cached texels
- **Drawing while the picture is shown**
  - 26: The old GPU's drawing ignores the picture, the new GPU's does not
  - 27: What the picture costs a long polygon
  - 28: Both GPUs pause a drawing at the start of a display line
  - 29: In the picture the new GPU also fetches the line, which holds a drawing for longer
  - 86: A long fill in the picture, by display width
  - 30: Copies in the picture
  - 31: Short timings in the picture differ from run to run, unless the start is tied to the line
  - 91: Switching the display off doesn't stop the new GPU from fetching the picture
- **GP1(01h) while something is being drawn**
  - 16: GP1(01h) stops a drawing part-way
  - 84: What a reset keeps of a drawing that has just begun
- **Pixels between VRAM and RAM**
  - 90: An upload by DMA2 in blocks of 32 or 64 words loses data at some moments, in blocks of 8 or 16 never
  - 89: A download by DMA2 in blocks over 16 words overruns the GPU's 64-word read buffer
  - 19: How long a transfer takes by block size
- **Open**
- **Moved to other chapters**
- **Against other emulators**
- **What cost us the most time**

## Conventions

- Cycles are CPU cycles (33.8688 MHz), read with Timer 2. A display line has 2,152 of them.
- **D** is the time from the store of a command's last word to the first GPUSTAT read that shows bit 26 set. "Bit 28's D" is the same for bit 28. Unless a finding says otherwise: the drawing is alone, its words are stored back to back, the start lies in the vertical blanking, and D is the fastest of eight starts. Tests that poll GPUSTAT in a loop have steps of about 45 cycles; they are called polled.
- W and H are what is drawn after clipping. Divisions by 2, 16 and so on are rounded as written; "floor" and "ceil" are down and up.
- **Old GPU:** SCPH-1000 and the first SCPH-1001 here. **New GPU:** SCPH-5000, 5501 (three units), 7001, 7501 (two units), 7502 (PAL), 9001 (two units), a second SCPH-1001 with the new GPU, and the SCPH-101 (PSone), whose times are the new GPU's. GP1(10h) tells them apart, the model number doesn't. "#2" and "#3" are further units.
- **State, not trait:** GP0(03h) keeps its value until it is written again or RESET is pressed. After a program that left it set, every new-GPU console is slow (finding 73). Logs in that state are left out and named.
- **Display off isn't "no picture".** The new GPU goes on fetching (finding 91). Times without the picture are those from the vertical blanking.
- "Held out" means: the law was made without this test and then checked on it. Rows are left out by a rule that doesn't look at the miss (their length by the law, or their size), and the rule is named.
- A line "psx-spx" compares with nocash's own text (no$psx 2.3) and the dev text as it stood on 2026-11-06. "The dev text" is the second.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`.


## The GPUs

### 1. GP1(10h) index 07h tells the old GPU from the new

**The new GPU answers 00000002h. The old GPU doesn't answer: GPUREAD keeps what it had.** The model number alone doesn't decide it. Of two SCPH-1001 consoles here, one has the old GPU and one (#2) the new. The SCPH-1000 has the old one. A program should put a known value into GPUREAD first (a VRAM read), because the leftover can be 2.
Corrected 2026-12-25: the old page said "every model except the SCPH-1001". It had one SCPH-1001 and no SCPH-1000.
Sure: 12 units, 101 logs.
Noticed by: a program that picks its transfer block size or its flips by GPU type.
Evidence: machine-id (1000 ×4, 1001 ×12, 1001 #2 ×3, 5000 ×13, 5501 ×27, 5501 #2 ×3, 7001 ×6, 7501 ×16, 7502 ×1, 9001 ×13, 9001 #2 ×2, 101 ×1).

### 2. What a program can see of the difference

**The two GPUs differ in read-back, in three GPUSTAT bits, in Y range, in texture colour depth, in rectangle flips, in fills at an odd X, and in speed.** All values are the same in every log of a type, except where the table says so.

| Probe | Old GPU (SCPH-1000, 1001) | New GPU and SCPH-101 |
|---|---|---|
| GP1(10h) index 0Ah to 0Dh, 1Ah, 1Bh, 1Dh | same answers as 02h to 05h | no answer |
| GP0(E3h), GP0(E4h) read back | Y has 9 bits | Y has 10 bits |
| Rectangle drawn with the area at Y 1008 to 1023 | nothing drawn | drawn, in VRAM row 496 |
| GPUSTAT bit 13 with interlace off | 0 | 1 |
| GPUSTAT bit 14 with GP1(08h) bit 7 set | 0 | 1 |
| GPUSTAT bit 15 after GP1(09h) = 1 and GP0(E1h) bit 11 | 0 | 1 |
| Texel times colour | colour's low 3 bits dropped | all 8 bits used (finding 65) |
| X flip of a rectangle, GP0(E1h) bit 12 | no flip, the bit is ignored | flips |
| Fill at X = 38Fh | X rounded down to 16, even pixels 16 further right | X rounded down to 16, on the SCPH-101 to 8 (finding 68) |
| Speed | finding 75 | findings 71 to 74 |

Bit 15 on the new GPU stays 1 when GP1(09h) goes back to 0.
The old GPU's rectangle with the flip bit reads texels 31, 31, then 0 in most logs, and a pattern of 31 and 0 in one log. That is a row of 32 texels run past its end. The random drawings of finding 61 show that the old GPU just ignores both flip bits.
Corrected 2026-12-25: the old page rested on one SCPH-1001. An SCPH-1000 reads the same. It also said that every other model is alike, which the SCPH-101's fill is not. Its DMA rows are now finding 90.
Sure: 12 units, 102 logs.
Noticed by: a program that flips rectangles with GP0(E1h) bits 12 and 13, or draws with 8-bit colour steps over a texture.
psx-spx: lists most of these.
Evidence: gpu-version (1000 ×10, 1001 ×15, 5000 ×7, 5501 ×6, 5501 #2 ×12, 7001 ×6, 7501 ×17, 7501 #2 ×1, 7502 ×10, 9001 ×6, 9001 #2 ×2, 101 ×10).

### 15. What GP1(10h) leaves in GPUREAD

**On the new GPU an index changes only the bits its value has. The bits above keep what GPUREAD held.** Indices 02h, 03h and 04h replace bits 0 to 19, 05h replaces bits 0 to 21, 07h and 08h replace the whole word (with 2 and 0). An unused index (00h, 06h and 0Fh were tried) changes nothing. On the old GPU 07h and 08h change nothing either.

Example: GPUREAD holds FFFFFFFFh and GP0(E2h) was set to 12345h. Index 02h then gives FFF12345h.
Extended 2026-12-25: the SCPH-1000, 101 and more units read the same.
Sure: 11 units, 38 logs.
Noticed by: test programs that print the raw word.
Evidence: gpuinfo-latch (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 88. GPUSTAT shows GP1(08h) directly, and GP0(E3h) and (E4h) keep one more Y bit on the new GPU

**GPUSTAT bits 17 to 22 are GP1(08h) bits 0 to 5, and GPUSTAT bit 16 is GP1(08h) bit 6.** This holds for 256 of 256 values on both GPUs. With interlace set or not, bit 14 follows bit 7 on the new GPU only.

| Command | Bits kept, old GPU | Bits kept, new GPU |
|---|---|---|
| GP0(E2h) | 0 to 19 | 0 to 19 |
| GP0(E3h), GP0(E4h) | 0 to 18 | 0 to 19 |
| GP0(E5h) | 0 to 21 | 0 to 21 |

Sure: 7 units, 8 logs.
Noticed by: a program that saves and restores the GPU's state through GP1(10h).
Evidence: gpu-info1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×2).

### 87. GP1(0Bh) can stop the new GPU, and GP1(0Bh) = 0 starts it again

**With GP1(0Bh) at 20Fh or more the new GPU doesn't finish a drawing: bit 26 never comes back.** GP1(00h) alone doesn't help. GP1(0Bh) = 0 alone does: an SCPH-5501 found dead (GPUSTAT 00042000h) drew again right after it, before any GP1(00h). With 1FEh or less the rectangle is drawn. The old GPU ignores the command at every value tried, 264h included.

A stopped GPU can look ready. While the rectangle hangs GPUSTAT reads 00802000h. After GP1(0Bh) = 273h and a GP1(00h) it reads bits 26 and 28 set, and only the next rectangle never ends (`gpu-revive`).

The same test sent GP1(09h) to (0Fh) and GP1(20h) to (3Fh) with ten arguments each and timed a rectangle of 8x128 after every one, by a poll with steps of about 42 cycles. GP1(10h) to (1Fh) weren't tried. Nothing changed the time by more than one step but GP1(0Bh). With 0Bh at 22h to 1FEh the rectangle reads one step more (42 cycles over 832), at 29 of 31 values. The old GPU reads such a step after every command of the scan, so it may be the test's own.
Corrected 2026-12-25: a first form of this page said that GPUSTAT shows the stop and that smaller values change nothing. A second form said that the GPU needs a GP1(00h) after GP1(0Bh) = 0.
Sure: 7 units, 22 logs. The exact border between 1FEh and 20Fh isn't known.
Noticed by: nothing known. A stopped GPU looks like a dead console until the register is cleared.
psx-spx: says the GPU crashes after a while when set to 274h to 7FFh. It stops from 20Fh on, at once in this test, and it can be started again.
Evidence: gpu-gp1scan (1000 ×1, 1001 ×2, 5501 #2 ×3, 7501 ×4, 7502 ×2, 101 ×1); gpu-revive (1000 ×1, 1001 ×2, 5501 ×1, 7501 ×2, 7502 ×2, 101 ×1).
Left out: gpu-gp1scan 5501 ×2 (both were made in the slow state of finding 73 (a base of 1,098 cycles). One stops from 20Fh on as the others do. The other is of an earlier build that never starts the GPU again, so every later command reads as stopped).

## What is drawn, pixel for pixel

### 61. One set of rules gives every pixel of 2,048 random programs

**The rules of findings 62 to 68 reproduce 344,064 of 344,064 picture hashes, on 8 consoles, with no miss.** `fuzz-gpu` builds 2,048 programs from a seed. Each holds one to six random commands: triangles and quads of every kind, lines and polylines, rectangles, fills, copies and uploads. The drawing area, offset, texture window, page, dither, flip and mask bits are random too. After each program it prints eight hashes, one for each 128x16 band of a 128x128 window. Each program starts with a fill, so the programs don't depend on each other. Two readers each wrote their own program from the text of this page alone. Each gave all 16,384 hashes on all 21 logs at its first run.

How many of the 2,048 programs go wrong when one rule is changed, on the SCPH-7001's log:

| Rule changed | Programs wrong | Finding |
|---|---|---|
| Right and bottom edge of polygons drawn too | 1,367 | 62 |
| Left edge left out | 1,359 | 62 |
| Edge taken at the pixel's middle, not its left side | 1,425 | 62 |
| Gradients start at the first vertex, not the leftmost | 751 | 63 |
| No half added at the start of a gradient | 1,212 | 63 |
| Gradients with 10, 11, 13, 16 or 20 fraction bits, not 12 | 1,000, 903, 820, 875, 878 | 63 |
| Flat polygons dithered | 250 | 64 |
| Flat lines not dithered | 159 | 64 |
| Rectangles dithered, flat ones and tinted textures | 128 | 64 |
| Modulated texel cut to 5 bits before the dither | 217 | 65 |
| Texel 0000h drawn | 974 | 65 |
| Texel's bit 15 not written | 910 | 65 |
| Texel's bit 15 lost when blended | 555 | 65 |
| Blend 0 as B/2 + F/2, each cut | 223 | 65 |
| Lines start in the middle of the pixel | 156 | 66 |
| Lines always from the first point to the second | 96 | 66 |
| Rectangles read every texel by itself | 81 | 67 |
| X flip starts at an even U | 7 | 67 |
| Fill's X not rounded | 225 | 68 |
| Palette not read again when only the depth grows | 10 | 70 |

No program goes wrong, so this test doesn't decide, when:

- an upright line's ends aren't swapped (finding 66),
- the texture coordinate of a long, thin triangle is limited instead of wrapped (63),
- a palette is loaded again when 4 bits follow 8 (70),
- a copy isn't done in blocks of 128 pixels (32),
- a triangle's edges are worked out exactly instead of in 32 fraction bits, or their step is cut toward zero (62).

What the 2,048 programs never contain: rectangles and fills over 63 pixels but the first fill of 256x256; copies over 32x32; uploads other than 4x4; coordinates outside -232 to 344, so no polygon at the size limit; fills that wrap; a texture that changes between two drawings; colour depth 3; a palette X other than 512; another end word than 55555555h; 480i; anything outside the 128x128 window. The result is a 16-bit hash for each 2,048 pixels. 266 of the programs show only their first fill.
Sure: 8 units, 21 logs.
Noticed by: anything that compares VRAM with a console.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 62. Which pixels a triangle covers

**A row is drawn from the left edge's pixel to the last pixel before the right edge. The rows go from the top vertex's to the one before the bottom vertex's. Pixel x is drawn if left edge <= x < right edge.**

```
vertex   x, y sign-extended from 11 bits, then the drawing offset added
quad     = triangle (v0,v1,v2), then triangle (v1,v2,v3)
sort by y: A top, B middle, C bottom              rows y = A.y ... C.y - 1
edge     X(vertex) = x * 2^32 + 2^32 - 2048       (a hair under the next pixel)
         step      = dx * 2^32 / dy, rounded away from zero
pixels of a row    = floor(left edge) ... floor(right edge) - 1
```

The same in exact arithmetic: from the first pixel at or right of the left edge to the last one left of the right edge. That gives 0 wrong programs too and is the simplest thing to write. In the form above the hair is needed: with the start exactly on the next pixel more than 1,000 programs go wrong (1,138 in ours; the number depends on which end an edge is followed from). The step's rounding isn't decided. Cut toward zero it gives 0 wrong programs too.
A triangle is not drawn at all if two of its vertices are 1,024 or more apart in x, or 512 or more in y. In a quad each half is judged by itself. (From psx-spx and emulators; no test here reaches that size.)
The drawing area GP0(E3h) and GP0(E4h) cuts every row, both ends included. The offset GP0(E5h) moves vertices, not the area.
So a triangle and its neighbour share an edge without a gap and without a pixel drawn twice. This is the usual "top-left" rule. The vertex's own place counts as the pixel's left side, not its middle.
Sure: 8 units, 21 logs.
Corrected 2026-12-25: a first form of this page said that the test doesn't need the last bits of the start and the step. That is so for the step, not for the start. A second form said that it needs them together or not at all.
Noticed by: seams and double-blended edges between semi-transparent polygons.
psx-spx: says that the lower-right coordinates are left out. The formula adds the rounding.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 63. Colours and texture coordinates: 12 fraction bits, from the leftmost vertex

**R, G, B, U and V each get two gradients, cut toward zero to 12 fraction bits. The start value is the leftmost vertex's, plus one half. Every pixel's value is worked out from there and bits 12 to 19 are used.**

```
leftmost vertex L:   if x1 <= x0:  L = (x2 <= x1) ? v2 : v1
                     else          L = (x2 <  x0) ? v2 : v0
det    = (x1-x0)*(y2-y1) - (x2-x1)*(y1-y0)
dv/dx  = trunc( ((v1-v0)*(y2-y1) - (v2-v1)*(y1-y0)) * 4096 / det )
dv/dy  = trunc( ((x1-x0)*(v2-v1) - (x2-x1)*(v1-v0)) * 4096 / det )
v(x,y) = ( (L.v * 4096) + 2048 + dv/dx*(x-L.x) + dv/dy*(y-L.y) ) >> 12,  then & FFh
```

A triangle with det = 0 draws nothing. The second triangle of a quad does all of this again with its own three vertices. In a flat or textured quad the whole quad has one colour.
In a long, thin triangle a value can run past FFh or below 0. The `& FFh` then wraps it. That comes from emulators: no program of finding 61 decides between wrapping and limiting. The gradient's cut error grows with the distance from L, so the choice of L is visible.
Sure: 8 units, 21 logs.
Noticed by: texture seams, and stray texels at the right edge of textured quads.
psx-spx: doesn't give the start or the fraction bits.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 64. Dithering: what gets it, and where in the sum

**The table's value is added to the 8-bit colour, then the sum is shifted right by 3 and limited to 0 to 31. The place in the table is the VRAM x and y, not the polygon's.**

```
        x&3 = 0    1    2    3
y&3 = 0      -4    0   -3    1
      1       2   -2    3   -1
      2      -3    1   -4    0
      3       3   -1    2   -2
```

| Primitive, GP0(E1h) bit 9 set | Dithered |
|---|---|
| Gouraud polygon, also semi-transparent | yes |
| Textured polygon with modulation (24h, 2Ch, 34h, 3Ch ...) | yes |
| Textured polygon, raw texels (25h, 2Dh ...) | no |
| Flat polygon | no |
| Line, flat or gouraud | yes |
| Rectangle of any kind | no |

Sure: 8 units, 21 logs.
Noticed by: every shaded game picture.
psx-spx: gives the same table and the same list. This is the check against consoles.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 65. Texel times colour, blending and the mask bit

**A 5-bit texel is multiplied by the 8-bit colour and shifted right by 4. That gives an 8-bit value for the dither, which is then shifted by 3 and limited.**

```
p      = (texel5 * colour8) >> 4            old GPU: colour8 & F8h
out5   = clamp( (p + dither) >> 3, 0, 31 )  dither 0 when it is off
texel 0000h (after the CLUT)  : pixel not written at all
raw texture (command bit 0)   : out = texel

semi-transparent: untextured, every pixel; textured, only texels with bit 15 set
  0:  (B + F) >> 1        B + F is added first, then halved
  1:  min(B + F, 31)
  2:  max(B - F, 0)
  3:  min(B + (F >> 2), 31)
bit 15 written = texel's bit 15 (0 for an untextured pixel)  OR  GP0(E6h) bit 0
GP0(E6h) bit 1: a pixel whose bit 15 is set in VRAM is left alone
```

Where a texel comes from, after findings 63 and 67 have given u and v:

```
window GP0(E2h):  u = (u & ~(maskX * 8) & FFh) | ((offsetX & maskX) * 8)       v the same with maskY, offsetY
page   GP0(E1h):  base X = bits 0-3 * 64 halfwords,  base Y = bit 4 * 256;      depth = bits 7-8:  0 = 4, 1 = 8, 2 = 15 bits, 3 as 2
halfword at       ( base X + (u >> 2, u >> 1 or u),  base Y + v );   4 bits: nibble u & 3, 8 bits: byte u & 1, lowest first
palette word      X = bits 0-5 * 16,  Y = bits 6-14;   colour n at X + n, read from the chip's copy (finding 70)
```

Depth 3 is psx-spx's; no program here uses it.
The blend mode is GP0(E1h)'s. A textured polygon's page word replaces its bits 0 to 8 (page, blend mode, colour depth), and they stay for every primitive after it.
The old GPU's `& F8h` shows as soon as a texture's colour isn't a multiple of 8. With colour 87h, the new GPU skips red 19 in a ramp and the old GPU shows the ramp unchanged.
Sure: 12 units, 123 logs.
Noticed by: glass, shadows and fades. Blend 0 with each half cut first is one step too dark on odd values.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6); gpu-version (1000 ×10, 1001 ×15, 5000 ×7, 5501 ×6, 5501 #2 ×12, 7001 ×6, 7501 ×17, 7501 #2 ×1, 7502 ×10, 9001 ×6, 9001 #2 ×2, 101 ×10).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 66. Lines

**A line has max(|dx|, |dy|) + 1 pixels, both ends included. It always runs from the left end to the right end. Its start sits a hair left of the pixel's middle, and a hair above it when the line goes up.**

```
n = max(|dx|, |dy|)       not drawn if |dx| >= 1024 or |dy| >= 512
if x0 >= x1 and n > 0:  swap the two ends (colours too)
X = x0 * 2^32 + 2^31 - 1024          step dx * 2^32 / n, rounded away from zero
Y = y0 * 2^32 + 2^31 - (dy < 0 ? 1024 : 0)        step dy * 2^32 / n, the same
colour c = c0 * 4096 + 2048          step trunc( (c1-c0) * 4096 / n )
n + 1 times:  plot( X >> 32, Y >> 32 ),  then add the steps
```

An upright line has x0 = x1, so its ends are swapped too. No program of finding 61 decides that, but the time shows the order (finding 58). A polyline is the same thing for each pair of vertices. The end word is checked from the third vertex on: `(word & F000F000h) = 50005000h`. The two size limits and this mask are from psx-spx. The test uses 55555555h only and has no line that long. In a gouraud polyline it stands in the colour's place.
Sure: 8 units, 21 logs.
Noticed by: wire frames, and pixels drawn twice where two parts of a semi-transparent polyline meet.
psx-spx: says lines include the end and are always dithered.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 67. A rectangle reads its texels in pairs from its first column

**Two neighbouring pixels share one texture read. The second pixel's texel is the next one after the first, inside the same cache line. If the first is the line's last texel, the second pixel repeats it.** A cache line holds 16 texels at 4 bits, 8 at 8 bits and 4 at 15 bits.

```
column i = 0, 2, 4 ...   (counted from the rectangle's own left side, hidden columns too)
a      = window( (U + i) & FFh )                texel of pixel i
b      = ((a & m) == m) ? a : a + 1             texel of pixel i + 1     m = 15, 7, 3
X flip : U is made odd first (U | 1), then U - i for every pixel, no pairs
```

With an even U and no texture window this changes nothing. With an odd U every 16th, 8th or 4th texel is drawn twice, and the one after it is left out. The second texel is not put through the texture window again, so it can come from outside the window.
Sure: 8 units, 21 logs. On the old GPU the flips are left out, because it hasn't got them.
Noticed by: sprites with an odd U, for example text cut at any place in a texture.
psx-spx: has the same fault as two errors ("Odd/Even Texcoord.X bugs"). The rule above is shorter and passes at all three depths.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 68. A fill rounds its X differently on the three GPUs

**The new GPU rounds X down to 16, the PSone (SCPH-101) down to 8. The old GPU rounds down to 16, except when X's low four bits are 0Fh: then every even pixel lands 16 to the right.**

| | X used | Width used |
|---|---|---|
| New GPU | X and 3F0h | ((W and 3FFh) + 0Fh) and not 0Fh |
| SCPH-101 | X and 3F8h | the same |
| Old GPU | X and 3F0h, and 16 more for even pixels if X's low bits are 0Fh | the same |

Y and height are cut to 9 bits, and both directions wrap (from psx-spx; no fill of finding 61 wraps). A fill ignores the drawing area, the offset and both mask bits. It writes its colour as 15 bits with bit 15 clear.
`gpu-version` fills 32 pixels at X = 38Fh and prints which ones changed. The SCPH-101 fills 388h to 3A7h there, the other new GPUs 380h to 39Fh. The old GPU leaves out the even pixels of 380h to 38Fh and writes those of 390h to 3AFh that belong to them. Of `fuzz-gpu`'s programs 225 depend on the rounding on the SCPH-7001. The SCPH-101's own hashes fit only with 3F8h, in all 6 of its runs.
Sure: 12 units, 123 logs. The PSone's rounding rests on one SCPH-101.
Noticed by: a game that clears a buffer at an X that isn't a multiple of 16. Its left neighbour is overwritten.
psx-spx: has both GPUs' rules, the 0Fh case too, but not the PSone's 8.
Evidence: fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6); gpu-version (1000 ×10, 1001 ×15, 5000 ×7, 5501 ×6, 5501 #2 ×12, 7001 ×6, 7501 ×17, 7501 #2 ×1, 7502 ×10, 9001 ×6, 9001 #2 ×2, 101 ×10).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 69. The mask bits act on copies and uploads, not on fills

**GP0(E6h) bit 0 sets bit 15 of every pixel that GP0(80h) and GP0(A0h) write. Bit 1 protects pixels with bit 15 set from both. GP0(02h) ignores both bits.** All 12 cases (4 settings, 3 commands) read alike on every console, old GPU included.

The width and height of a copy or an upload are ((W - 1) and 3FFh) + 1 and ((H - 1) and 1FFh) + 1, so 0 means 1,024 and 512. That part is psx-spx's; `fuzz-gpu` uses small sizes only.
Sure: 10 units, 28 logs.
Noticed by: a picture uploaded over a masked frame, or a game that leaves E6h set when it copies its screen.
Evidence: gpu-copy-mask1 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).


## Commands, the FIFO and GPUSTAT

### 10. When GPUSTAT bits 28 and 26 come back after a small command

**Bit 28 comes back when the command's words are taken (for a line or a polygon, when its set-up is done). Bit 26 comes back when the drawing is finished.** The test stores the words back to back, runs k NOPs and reads GPUSTAT once. The table gives the first k at which a bit reads 1.

| Command | Bit 28 | Bit 26, new GPU | Bit 26, old GPU |
|---|---|---|---|
| Fill 16x16 | 13 | 120 | 144 |
| Flat rectangle 16x16 | 13 | 192 (200 in two logs, 208 in one) | still 0 at 240 (2 logs) |
| Flat rectangle 1x1 | 13 | 26 (25 in 5 of 31 logs) | 21 |
| Textured rectangle 16x16, 4 bits | 12 | 168, or 200 to 208 | 168 (SCPH-1000), 240 (SCPH-1001) |
| Flat line, 16 across | 21 | 56 | 44 |
| Flat triangle, legs of 8 | 31 | 96 | 96 |

The read comes about 2 cycles after the NOPs. k goes up by 1 to 47 and by 8 from 48 on, so a number of 48 or more is up to 7 too high, or 15 where the k before it is left out. Bit 26 can read 0 again at a later k, since every read is a drawing of its own and some are held up. In the one log of the SCPH-7502 the 16x16 rectangle's bit is 1 at 208, 0 again at 216 and 1 from 232 on (224 runs cold, see below). Other consoles have such a 0 at 216 or 224 too, after a 1 at 192. That is more than a refresh costs (finding 28), so it is probably the picture's fetch (finding 29). Exact times by size are in findings 71 to 78.
The textured rectangle has two values because the test doesn't fill its texture. The texels are what the program before left there. Texels of 0000h aren't drawn, which takes less time. The texels are in the cache in both cases, since the test draws three times and reads after the third.
**Left out:** the test has a function of its own for each k. Some of them lie on the same lines of the instruction cache as the loop that calls them. They run from RAM every time and read too late, and a single early 1 is their sign. Up to k = 47 they are 31 (fill), 18, 32 and 42 (rectangle), 20 and 45 (1x1), 7 and 36 (textured), 13, 14 and 40 (triangle), and some more of the steps of 8.
Extended 2026-12-25: an SCPH-1000 and an SCPH-101 were added.
Corrected 2026-12-25: the page counted the reads that came too late. It gave 7 for the textured rectangle's bit 28, 20 for the 1x1's bit 26 on both GPUs, and 224 for the old GPU's rectangle. It also took the two values of the textured one for a matter of the cache.
Sure: 11 units, 33 logs.
Noticed by: a program that polls bit 28 before a DMA, or bit 26 before the next command.
Evidence: gpu-cmd-ready (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).
Left out: gpu-cmd-ready 5501 ×1 (the slow state of finding 73).

### 12. A GP0(A0h) upload's words

**After GP0(A0h), its position, a size of 2x1 and the one data word it needs, stored back to back, bit 28 comes back at k = 6 and bit 26 at k = 16 (old GPU 11).** Until then all three bits (26, 27, 28) read 0. With the three header words alone bit 28 comes back at k = 5, and bit 26 stays 0 until all the data has come. With a size of 256x1 and only the first word bit 28 comes back too, at k = 6, and bit 26 stays 0.
Sure: 11 units, 52 logs.
Noticed by: nothing known.
Evidence: gpu-a0-ready (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 13. GPUSTAT bit 27 after GP0(C0h)

**Bit 27 rises once the first words are fetched, later for a bigger copy, up to a limit: k = 39 on the new GPU, between 49 and 52 on the old, for every copy 64 pixels wide or more.** First k with bit 27 set after the size word. The four words, a GP0(01h) first and then the copy's three, are stored back to back:

| Copy | New GPU | Old GPU |
|---|---|---|
| 2x1 | 20 - 22 | 16 |
| 4x1 | 21 - 22 | 18 |
| 8x1 | 23 | 22 |
| 16x1 | 27 | 30 - 31 |
| 32x1 | 36 - 37 | 48 |
| 64x1, 128x1, 1024x1 | 39, 39, 39 | 52, 52, 52 |
| 1024x512 | 39, in 6 logs of 32 44 | 52 |
| 2x2 | 25 | 24 |

From 40 on k goes up by 4, so the old GPU's 48 can be 45 to 48. So small copies cost about one cycle more for each further word on the new GPU and two on the old. With a load in front of each of the four words, bit 27 rises at k = 17 instead of 20 (2x1). Now and then the bit reads 0 again for a moment after it has risen, on every console.
The reads at k = 32 to 35 are left out. The code of these four lies on the same lines of the instruction cache as the test's loop, so it runs from RAM each time and reads too late.
Extended 2026-12-25: the SCPH-1000 reads as the SCPH-1001.
Corrected 2026-12-25: the old page counted those four reads, and so gave k = 32 as the limit on both GPUs.
Sure: 11 units, 77 logs.
Noticed by: GameShark programs that read GPUREAD only if bit 27 is still clear at their check, a few cycles after the size word. If bit 27 is set too early, they wait for ever.
Evidence: gpu-c0-size (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); gpu-c0-gaps (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).
Left out: gpu-c0-size 5501 ×1 (the slow state of finding 73).

### 14. Reading GPUREAD before bit 27 is set takes nothing

**A read of GPUREAD a few cycles after GP0(C0h) leaves the transfer open.** The next commands then wait behind it: bit 27 stays set, bits 26 and 28 stay clear, and the next good read gets the old transfer's word. In `gpu-c0-ready` this happened at the first probe, and every probe after it (k = 0 to 63) found bit 27 set and bits 26 and 28 clear, at once.
Sure: 11 units, 38 logs. This is read from the pattern. The value of the early read was not printed.
Noticed by: nothing known.
Evidence: gpu-c0-ready (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 17. A full FIFO doesn't stop the CPU. New words overwrite old ones

**The FIFO holds 16 words. A store to GP0 never waits. One word too many overwrites the oldest one. How many words fit behind a running command depends on the command: 18 behind a rectangle, a fill or a copy, because the GPU has already taken two of them out, and 16 behind a quad.** `fifo-burst` writes 128 words (64 one-pixel dots) as fast as it can:

| GPU | Cycles for the 128 stores | Dots drawn of 64 |
|---|---|---|
| Behind a 320x240 fill | 352 - 360 | 9 |
| Behind a 256x128 copy | 352 - 368 | 9 |
| Idle | 856 - 864 | 46 - 48 |
| Bit 26 checked before each dot | 3,184 - 3,272, old GPU 2,656 - 2,672 | 64 |

Two tests put a white polyline behind a slow drawing and then store K more words. The line is whole up to this many words, its own included:

| Drawing in front | Line of 4 words (gpu-fifo-cpuover) | Line of 5 words (gpu-fifo-cpuover3) |
|---|---|---|
| Slow flat quad 28h | 16 | 16 |
| Flat rectangle 60h, 128x64 | - | 18 |
| Raw-textured rectangle 65h, 128x64 | - | 18 |
| The same, it and the line by DMA2 | - | 18 |

With one word more, the line is damaged. Behind the quad 8 of its pixels are left, from 17 to 19 words for the line of 4 and from 17 to 20 for the line of 5. With more words none is left. Behind a rectangle the line of 5 is drawn wrong at 19 and 20 words. From 21 on its end word is overwritten, and the GPU takes everything after it for more corners and never gets ready again (324 of 324 trials, by the CPU and by DMA2). GP1(01h) frees it. The dots of `fifo-burst` say the same, 9 dots of 2 words behind a fill or a copy.
Finding 49 has the DMA2 side, 50 and 51 have what GPUSTAT bit 25 counts.
Corrected 2026-12-25: a first form of this page said 16 behind every command. Extended: `gpu-fifo-cpuover` and `-cpuover3` give the depth to the word; more units.
Sure: 12 units, 50 logs.
Noticed by: a program that sends too many words to a busy GPU. On a console part of its picture is missing. An emulator that keeps every word hides the fault.
psx-spx: has the 16 words and the overwriting. It has a list of how many words of the next command are taken out early, by that next command, with 0 for a line. Here it is 0 behind a quad and 2 behind a rectangle, so the running command matters too.
Evidence: fifo-burst (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); gpu-fifo-cpuover (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); gpu-fifo-cpuover3 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1).

### 49. A linked list overruns the FIFO in the same way

**DMA2 with GP1(04h) = 2 sends a node's words without looking at the FIFO. Behind a fill a node of up to 18 words arrives whole. From 19 on, the newest words overwrite the oldest.** `gp0-overrun` sends one node of one-pixel dots behind a 640x480 fill (`#` = drawn):

```
N 18   #########
N 19   #.#######
N 24   #...########
N 32   #.......########
N 33   ................     the GPU never gets ready: the 5-bit count has gone round to 0
N 34   #................
```

18 is 16 in the FIFO, one in the decoder and one at the FIFO's output. Behind a quad only 16 fit when the CPU sends them (finding 17); by DMA2 that wasn't tried. To an idle GPU a node of 24 words or more loses dots too, because words come at one a cycle and a dot takes longer. With GP1(04h) = 1, blocks of up to 10 words lose nothing behind the fill. With blocks of 12 words 35 of 48 trials lost one of the 64 dots and the others none. With blocks of 16 words 43 of 48 trials lost two dots and the others three or four. This is about commands. Picture data goes with GP1(04h) = 2, and there blocks of 16 are safe (finding 90).
Extended 2026-12-25: it was one console. Now both GPUs read the same patterns.
Corrected 2026-12-25: a first form of this page said 18 behind any busy GPU.
Sure: 7 units, 16 logs.
Noticed by: a program that puts more than 16 words into one node. Two GP0(3Ch) quads in one node are enough, if the GPU is busy.
psx-spx: the dev text has the same rule: nodes of up to 17 words arrive whole, one of 19 doesn't (18 isn't mentioned).
Evidence: gp0-overrun (1000 ×1, 1001 ×2, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 50. GPUSTAT bit 25 with GP1(04h) = 1 falls when 9 words are counted

**The count goes up with each word stored and wraps at 32. Bit 25 is 1 while the count is below 9.** Behind a copy or a triangle, whose own words are gone, it falls at the 10th word (one word has left the FIFO and waits in the decoder). It rises again at word 33, where the count wraps, and falls at word 42. These are words that the test gave time to settle. Stored and read as fast as possible, bit 25 shows it one word later: the 11th behind a copy or a fill, the 6th instead of the 5th behind a flat quad. NOPs are not counted: they leave at once. With GP1(04h) = 2, bits 25 and 28 both fall at the second waiting word (`gpu-dreq-fill`).
Extended 2026-12-25: six more units, both GPUs; the mode 2 line is new.
Sure: 7 units, 37 logs.
Noticed by: nothing known. It is what DMA2 looks at between blocks.
psx-spx: nocash's text has the same limit. The dev text's "about 11" counts words stored.
Evidence: gp0-bit25 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gp0-bit25b (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-dreq-fill (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 51. A quad's own words stay in the FIFO during its first half

**While the first triangle of a quad is drawn, all words of the quad but one vertex are still counted.** Bit 25's count wraps early by that many words:

| Quad | Words | Still counted |
|---|---|---|
| 28h flat, 2Ah semi | 5 | 4 |
| 38h gouraud | 8 | 6 |
| 2Ch textured | 9 | 7 |
| 3Ch gouraud, textured | 12 | 9 |

A triangle, a rectangle and a copy have none left. Before that, until its set-up ends, a polygon of 9 words has all of them counted, the 12-word quad at least 9. Bit 25 can't show more. With GP1(04h) = 1, DMA2 starts no block while 9 words are counted. A 3Ch quad holds it back by itself until its first half is drawn. A 34h triangle and a 2Ch quad do so only during the set-up. Behind the other quads it takes 2 to 5 more words.
Extended 2026-12-25: it was one console. Seven units read the same rows.
Sure: 7 units, 24 logs.
Noticed by: the timing of quads sent in DMA blocks.
psx-spx: nocash says that the next command is taken out early only after the quad's first triangle is drawn. It doesn't say how much of the quad is still in. The dev text counts how many words fit behind a quad during its first half: 6, 4, 3 and 1 for 28h, 38h, 2Ch and 3Ch, for an unknown reason. The table explains them: each is 10 less the words still counted.
Evidence: gp0-bit25b (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gp0-bit25c (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

### 81. Words stored back to back finish 4 to 7 cycles later than spaced words

**If a triangle's last words are stored right behind each other, bit 26 comes 4 to 7 cycles later than when each word comes a few cycles after the one before, and bit 28 comes 5 later (flat triangles and a sprite).** The clock starts at the last store in both cases. The GPU needs about 5 cycles to take a word, and stores come every 3.

| Primitive | Later by, bit 26 |
|---|---|
| Flat triangles, 3 shapes, 6 ways to store close together | 5 |
| Flat and semi-transparent triangles, 5 shapes | 4 - 5 |
| Gouraud and textured triangles, 3 shapes | 6 - 7 |

The difference doesn't depend on the size: triangles 32 and 96 wide with 12 heights from 0 to 24 differ by 5 (flat), 6 (textured) and 7 (gouraud) in every case. Bit 28 moves by the same 5 in gpu-tri-lag. The bit-28 rows of gpu-tri-lag2 are left out. Its search for the spaced words' bit 28 is a second copy of the same code. It lies on the same lines of the instruction cache as the probe, so the probe runs from RAM and reads late every time. A 16x16 sprite's bit 28 comes at D = 8 with the words back to back and at 3 with 2 NOPs or more between them, and its bit 26 moves by the same 5. That is with palette and texels cached. When the palette is loaded it goes from 32 to 27 with 2 NOPs and 20 with 8 (finding 70).

How the tests of this chapter store their words, read in their sources:

| Way | Tests | Reads less than back to back by |
|---|---|---|
| Straight from registers, 3 cycles apart or less | the gpu-shape-time family, gpu-wh and the others that this list doesn't name | - |
| A loop of load, two sums, branch and store | gpu-outside2 to 5, gpu-degen, gpu-degen2, gp0-bit25c (findings 53, 54, 57, 58, 60, 51) | 3 for a triangle (50 against gpu-outside's 53), 4 for a rectangle (28 against 32), 2 for a flat line (inside, level: 160 against 162 by finding 76) |
| Load, NOP and store for each word | gpu-clip-edge, gpu-semi-fill and -fill2 (60, 93), gpu-tri-scan (73) and the gpu-tri- tests of finding 74 | Triangles: 5 flat, 6 textured, 7 gouraud. 5 for a sprite (177 for 16x16 cached, against 182), 4 for a flat semi rectangle (316 against 320) |
| Compiled C, a call or a loop | tests that poll, gpu-cut-fill1 to 3, gpu-cut-start1 | not known |

Numbers from the second and third row are marked "spaced" where they stand.
Sure: 10 units, 88 logs.
Extended 2026-12-25: the list of tests.
Corrected 2026-12-25: a first form of this page used those rows and said that a shaded triangle's bit 28 comes 32 or 33 cycles later.
Noticed by: anyone who compares two timing tests. The same triangle can read 80 in one and 85 in the other.
Evidence: gpu-tri-lag (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1); gpu-tri-lag2 (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1); gpu-tri-height (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-spr28-1 (1001 ×1, 7001 ×1, 101 ×1); gpu-outside (1000 ×1, 1001 ×2, 5501 #2 ×5, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside4 (5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-semi-fill (7001 ×1, 7501 ×1, 101 ×1); gpu-clip-edge (7001 ×1, 7501 ×1, 101 ×1); gpu-shape-time (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: gpu-shape-time 5501 ×1 (the slow state of finding 73); gpu-clip-edge 1001 ×1 (the same, old GPU); gpu-outside4 1000 ×1, 1001 ×2 (the same); gpu-shape-time 1000 ×1, 1001 ×2 (gpu-semi-fill has no log of the old GPU to compare with).

### 82. A polygon or line stored right behind an upload loses its first parameter

**If the command word of a polygon or line (tried: GP0(20h), (28h), (30h) and (40h)) follows the last data word of a CPU-fed GP0(A0h) by 3 cycles, the word after it is lost.** The GPU then waits for one more word than was sent, and draws a wrong shape when it comes. This happens on both GPUs. The gap counts from the last data word. How fast the data came (0 to 16 NOPs between the words) doesn't matter on the new GPU.

| NOPs before the command | 1-word upload, runs lost | 2 to 9 words, runs lost |
|---|---|---|
| 0 | 72 of 72 | 204 of 204 |
| 1 | 72 of 72 | 0 of 216 |
| 2 | 0 of 72 | 0 of 216 |

- What decides about 1 NOP is the upload's last row, not its size. If the last row is one word (1 or 2 pixels wide), the window is 4 cycles instead of 3. In `gpu-a0-lose5` the uploads 1x1, 2x1, 1x4, 2x2, 2x3 and 2x6 lose at 1 NOP in 176 of 176 trials, and those 3 to 16 pixels wide in 0 of 304.
- Four rows of the two tests are left out of these counts, because they say the opposite of the rest, the same way on every console: 4x2 at X = 100 (0 NOPs), 12x1 and 2x2 at X = 101 (1 NOP), and 4x1 with 16 NOPs between its words. That isn't the upload's X or pace. We worked out where the stores of all 112 rows with 0 or 1 NOP lie in the program file. In these four, and in no other, the loop that waits between the warm-up and the trial throws the last data word's line or one of the next two out of the instruction cache. So a cache miss falls among those stores and changes the gap.
- Lost: 20h flat triangle, 28h quad, 30h gouraud triangle, 40h line. Not lost: 60h rectangle, 02h fill, 80h copy.
- On the old GPU the 0 NOP column is the same. At 1 NOP it is another rule, and not a clear one. Behind a one-word upload it loses in 12 of 12 trials if the upload's own words are back to back, and in 1 of 60 if there are NOPs between them. It also loses behind 3x3, 4x2 and 4x3 (8, 8 and 8 of 8), where the new GPU doesn't. At 2 to 4 NOPs, where the new GPU never loses, the old one still does now and then: behind one word in 5, 0 and 6 of 72 trials at 2, 3 and 4 NOPs, behind longer uploads in 9, 5, 19 and 6 of 216 at 1 to 4.

The stores ran from the instruction cache. A cache miss between them opens the gap, so real code rarely hits this.
Corrected 2026-12-25: the four rows with a cache miss, and the old GPU's part.
Sure: 7 units, 17 logs. The old GPU is one SCPH-1001.
Noticed by: a program that writes a small upload and a polygon in one unrolled run of stores. It hangs on a console and not on an emulator.
Evidence: gpu-a0-lose4 (1001 ×6, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); gpu-a0-lose5 (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1).

### 85. New GPU: polling GPUSTAT doesn't slow a drawing, and when GP0(E1h) shows

**A drawing takes the same time whether the CPU idles, reads I_STAT or reads GPUSTAT back to back.** For a 320x240 sprite of 82,022 cycles the three differ by 19 cycles, for a 320x32 sprite by 10 and for a flat 320x240 rectangle by 27 to 29. On the PAL console it is 6, 16 and 36. The loop that waits for the end has steps of 8 to 10 cycles. The display was on, the sprite's texels were all 0000h, and in all three cases the last 1,500 cycles or so are polled.
A GP0(E1h) store shows in GPUSTAT bits 0 to 10 after a few cycles. Number of NOPs between the store and the read from which the new page is there:

| Code cached | Not cached | The store through KSEG1, not cached | Behind a 16x2 fill, not cached |
|---|---|---|---|
| 4 | 1 | 1 | 14 |

The test calls the last two cached. But it empties the cache in every round before they run, so their code comes from RAM, and each further NOP can cost several cycles. Their columns are NOPs, not cycles.
With cached code and 3 NOPs bit 28 is back and the page bits are still the old ones.
Sure: 5 units, 11 logs. The GP0(E1h) part rests on one SCPH-7001.
Noticed by: nothing known.
Evidence: gpu-poll-draw (5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); gpu-e1-vis1 (7001 ×6).
Corrected 2026-12-25: a first form of this page gave only the 4 NOPs of the first case, and a second one called the last two cached.

### 83. While one drawing runs, bit 28 says whether another one waits

**A lone rectangle, sprite or fill lets bit 28 come back within 16 cycles and holds only bit 26 until it is done. If a second one is stored behind it, bit 28 stays clear until the first is finished.** So bit 28 means "nothing complete waits in the FIFO" and bit 26 means "nothing is being drawn".

| Drawing | Readings between D = 16 and its end | With bit 28 set and bit 26 clear |
|---|---|---|
| Sprite, rectangle or fill, alone | 1,829 | 1,829 |

| Two sprites or rectangles stored together | Readings until the first one's end | With both bits clear |
|---|---|---|
| | 755 | 755 |

A polygon holds bit 28 during its set-up too (finding 11), and a quad during its first half (finding 25).
Sure: 5 units, 5 logs. New GPU only.
Noticed by: programs that wait for bit 28 before each primitive. They are always one primitive ahead of the drawing, not in step with it.
Evidence: gpu-stat28 (5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1).

## How long drawing takes

The clock starts at the store of a command's last word. **D** is the first delay at which one GPUSTAT read shows bit 26 set. The primitive is alone, the GPU was idle, its words come back to back, and the vertical blanking is on, so no picture is fetched. D is found to the cycle by a binary search over the delay, at eight start points along a line. The fastest one is used. W and H are the size in pixels, and p = floor(W/2) is the number of pixel pairs in a row.

A display line start still costs time in the vertical blanking (finding 28). So the laws are tested on drawings shorter than one display line (2,152 cycles), and what a longer one pays per line is given apart. "Held out" means tests that weren't used to find the law.

### 71. New GPU: a flat rectangle

**Pixels are made in pairs, one pair a cycle. A writer behind them stores 4 pixels a cycle, in blocks of 32 pixels counted from the row's start.**

```
D        = first(W) + (H - 1) * row(W)
row(W)   = max( 4.5,  4 + p/2,  2 + p )
first(W) : free = 0
           for each block k of n = min(32, W - 32k) pixels:
               asked = 20 + floor( (32k + n) / 2 )          when the block's last pixel is made
               free  = max(asked, free) + (k = 0 ? 2 : 0) + floor(n / 4)
           first = free
```

So one row of 32 takes 46, and rows after the first cost 4.5 cycles up to 3 pixels wide, 10 at 16 and 34 at 64. From 8 pixels wide a row costs 2 cycles and half a cycle a pixel. A tall, thin rectangle is dear: 256x2 takes 285 cycles and 2x256 takes 1,170.

| Test | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|
| gpu-shape-time family, 63 shapes | 1,848 | 95% | 6 (128x32) |
| Held out: gpu-wh, gpu-whv, gpu-whv2 (1x1 to 128x64, finding 73's settings too) | 7,180 | 97% | 2 |
| Held out: gpu-spr-w1, one row, W = 1 to 72 | 432 | 100% | 0 |
| Held out: gpu-spr-w2, 2 and 3 rows, W = 1 to 72 | 864 | 100% | 0.5 |

The place in VRAM doesn't matter, but for finding 59's: 8 wide in the last 8 columns before X = 512 or 1024 costs half a cycle a row more. A rectangle that takes several display lines pays 4 - 11 cycles a line more.
Sure: 8 units, 164 logs.
Noticed by: games that build the picture from thin columns or many small rectangles. A cost by area alone is wrong by up to 4 times.
psx-spx: the dev text has a set-up, a cost for each row and one for each pixel, and more for narrow rectangles: 4.5 cycles a row in all up to 3 pixels wide. That agrees with the 4.5 here.
Extended 2026-12-25: replaces the table of finding 23.
Evidence: gpu-shape-time, 18, 24, 26 (5000 ×26, 5501 ×24, 5501 #2 ×12, 7001 ×24, 7501 ×16, 7502 ×4, 9001 ×8, 101 ×4); gpu-wh, gpu-whv, gpu-whv2 (5501 ×3, 5501 #2 ×9, 7001 ×1, 7501 ×12, 7502 ×6, 101 ×3); gpu-spr-w1 (5501 #2 ×2, 7501 ×2, 101 ×2); gpu-spr-w2 (5501 #2 ×2, 7501 ×2, 101 ×2).
Left out: gpu-shape-time, gpu-shape-time18, gpu-shape-time24, gpu-shape-time26 1000 ×4, 1001 ×8 (old GPU, finding 75); of these tests 5501 ×1 (a session in which a stray GP0(03h) had left the console slow (finding 73)); of these tests 5501 ×2 (the same slow state, these runs were made to map it); gpu-wh, gpu-whv, gpu-whv2 1000 ×3, 1001 ×6 (old GPU, finding 75); gpu-spr-w1 1001 ×2 (old GPU, finding 75); gpu-spr-w2 1001 ×2 (old GPU, finding 77); rows of the held-out tests that last 1,350 cycles or more by the law, because no start point lets them miss a display line start (124 rows).

### 72. New GPU: semi-transparent and mask-checked drawing without a texture

**Every row costs 7 + p + 3.5 for each full 16 pixels. The first pixels cost up to 7 more, and there is a start of 17.**

```
D = 17 + min(7, p) + H * ( 7 + p + 3.5 * floor(W / 16) )
```

A flat opaque rectangle costs the same as a semi-transparent one when GP0(E6h) bit 1 (check the mask) is set.  The read-back of the old pixels is what costs, 16 pixels at a time.

| Test | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|
| gpu-shape-time family, 105 shapes | 3,052 | 100% | 25.0 |
| Held out: gpu-wh, gpu-whv, gpu-whv2, semi and mask-checked | 4,320 | 100% | 0.5 |

A drawing that takes several display lines pays 23 to 26 cycles more for each line (nine tenths of the readings).
Sure: 8 units, 209 logs. The mask-checked rows are in gpu-wh and gpu-whv.
Noticed by: shadows, water and full-screen fades.
psx-spx: the dev text has 8 cycles a row and 0.78 a pixel, and notes a step of 5 to 6 cycles a row at widths 16 and 32. The law's step there is 4.5: a pair and a full block more.
Evidence: gpu-shape-time, 24, 34, 35, 36, 37 (5000 ×37, 5501 ×36, 5501 #2 ×18, 7001 ×36, 7501 ×24, 7502 ×6, 9001 ×12, 101 ×6); gpu-wh, gpu-whv, gpu-whv2 (5501 ×3, 5501 #2 ×9, 7001 ×1, 7501 ×12, 7502 ×6, 101 ×3).
Left out: of these tests 5501 ×1 (the slow state of finding 73); gpu-shape-time, gpu-shape-time24, gpu-shape-time34, gpu-shape-time35, gpu-shape-time36, gpu-shape-time37 1000 ×6, 1001 ×12 (old GPU, finding 75); of these tests 5501 ×2 (the slow state of finding 73); gpu-wh, gpu-whv, gpu-whv2 1000 ×3, 1001 ×6 (old GPU, finding 75); rows of the held-out tests that last 1,350 cycles or more by the law (256 rows).

### 73. New GPU: fills, and what GP0(03h) does

**A fill takes 16 + H * (5 + ceil(W/16)) cycles. GP0(03h) sets a waiting time from 0 to 15 after each row's writes, for every kind of drawing. It is the reason why some consoles ran slow in one session and not in another.**

```
fill:        D = 16 + H * ( 5 + ceil(W/16) )
GP0(03h) = v (low 4 bits):
             the pause between two rows is 2 + v cycles instead of 2, and v more after the last row
             row(v) = max( row(0),  2 + q + v )         D(v) = D(0) + v + the rows' differences
             q = floor(W/2) for a rectangle, ceil(W/16) for a fill, the pixels of a row for a line
triangle:    in finding 74's walk "t += 2" becomes "t += 2 + v", and D gets v more
copy:        D(v) = D(0) + v * H
```

So a value of 1 already slows flat rectangles of 8 or more pixels by v a row, and leaves semi-transparent ones alone up to about 5 (their rows are longer than the wait). Bits 4 to 23 do nothing. GP1(00h) keeps the value. The console's RESET button clears it. The old GPU ignores the command.

| Law | Test | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|---|
| Fill, v = 0 | gpu-shape-time, -time2 (7 shapes) | 210 | 100% | 0 |
| Fill, v = 0, 4, 8, 15 | gpu-whv2 | 88 | 100% | 0 |
| Fills 64x64, 256x32 and 16x128, v = 0 to 15 | gpu-fill-tc | 120 | 100% | 0 |
| Flat triangles, half of 8x32 and of 64x32, v = 0 to 15 | gpu-whv | 352 | 100% | 0.5 |
| Lines `32,0` and `0,32`, v = 0, 4, 8, 15 | gpu-whv2 | 88 | 63% | 2.0 |
| Copy, v = 0 to 15 | gpu-whv | 1,896 | 100% | 3 |

Sure: 10 units, 118 logs. Shaded and textured triangles were not timed with it. That GP1(00h) keeps it and RESET clears it is from sessions with a slow console, not from one test.
Noticed by: a program that sends 03000000h plus a stray value. Every later program on that console runs slower until RESET, by up to 4 times for thin shapes. A test that times drawing should send GP0(03h) = 0 first: `gpu-tri-scan` read 1,715 to 1,721 for one triangle on the SCPH-7001 and 101, where a program had left a value, and 1,700 with that command in front (words spaced, finding 81). The SCPH-5501 read 1,700 both times.
psx-spx: nocash's text says 3x128 gets about 4 times slower at 0Fh, and gives no law. The dev text calls the command unknown.
Extended 2026-12-25: this answers finding 18's open question and replaces the fill part of finding 35.
Evidence: gpu-shape-time, 2 (5000 ×14, 5501 ×12, 5501 #2 ×6, 7001 ×12, 7501 ×8, 7502 ×2, 9001 ×4, 101 ×2); gpu-wh, gpu-whv, gpu-whv2 (5501 ×3, 5501 #2 ×9, 7001 ×1, 7501 ×12, 7502 ×6, 101 ×3); gpu-fill-tc (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1); gpu-tcwords (1000 ×1, 1001 ×2, 5501 ×1, 5501 #2 ×3, 7501 ×4, 7502 ×2, 101 ×1); gpu-tri-scan (5501 #2 ×2, 7001 ×2, 101 ×2).
Left out: of these tests 5501 ×2 (made in the slow state itself); gpu-shape-time, gpu-shape-time2 1000 ×2, 1001 ×4 (old GPU, finding 75); of these tests 5501 ×2 (made in the slow state itself); gpu-wh, gpu-whv, gpu-whv2 1000 ×3, 1001 ×6 (old GPU, finding 75); 216 copy rows of 1,350 cycles or more by the law.
### 18. GP0(03h) slows later drawing, on the new GPU only

**With `0300000vh` sent before it, a flat 3x128 rectangle takes 650 - 660 cycles at v = 1, 959 - 1,002 at 4, 1,472 - 1,524 at 8 and 2,378 - 2,389 at 15.** A 64x64 rectangle goes from 2,336 - 2,476 to 3,294 - 3,423. The old GPU ignores the value: at 1 to 15 it reads 956 - 1,006 and 2,551 - 2,605, up and down without order.
At v = 0 the 3x128 reads more than at 1, 677 - 766 (new) and 1,014 - 1,016 (old). That is its first drawing, with a cold instruction cache, not the value. The test polls, so its steps are about 45 cycles. Finding 73 has the exact law and answers what was open here.
Corrected 2026-12-25: the old page took the first drawing's time for the value 0's, which made the effect look smaller than it is.
Sure: 12 units, 102 logs.
Noticed by: see finding 73.
Evidence: gpu-version (1000 ×10, 1001 ×15, 5000 ×7, 5501 ×6, 5501 #2 ×12, 7001 ×6, 7501 ×17, 7501 #2 ×1, 7502 ×10, 9001 ×6, 9001 #2 ×2, 101 ×10).

### 35. Fills

**The new GPU fills 16 pixels a cycle and pays 5 cycles a row, the old one 7.** The laws are in findings 73 (new) and 75 (old).

| Fill | New GPU | Old GPU |
|---|---|---|
| 16x16 | 112 | 138 |
| 64x4 | 52 | 54 |
| 16x64 | 400 | 522 |
| 64x64 | 592 | 714 |

A long fill also pays for the display (findings 26 and 86).
Corrected 2026-12-25: the old page gave "14 to 16 pixels a cycle plus 5 to 6 cycles a row" as a fit. The law is exact.
Sure: 10 units, 33 logs.
Noticed by: games that clear a buffer in many small fills.
Evidence: gpu-shape-time (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: gpu-shape-time 5501 ×1 (the slow state of finding 73).

### 23. Rectangles by shape, new against old

**The same area costs very different times by shape.** Fastest D:

| Shape | New GPU | Old GPU |
|---|---|---|
| Flat 1x1 | 21 | 16 |
| Flat 8x8 | 69 | 90 |
| Flat 16x16 | 183 | 234 |
| Flat 64x64 | 2,207 | 2,480 |
| Flat 256x2 | 285 | 278 |
| Flat 2x256 | 1,170 | 1,802 |
| Semi 16x16 | 320 | 490 |
| Semi 64x16 | 872 | 1,642 |
| 15-bit sprite 16x16, texels cached | 182 | 233 |
| 15-bit sprite 64x4 | 746 | 974 |

The commands with a fixed size (68h, 70h, 78h) cost the same as 60h with that size. The laws are in findings 71, 72 and 75.
Corrected 2026-12-25: the old page called the 64x4 sprite "cached texels". Its texels are not in the cache, and most of its time is fetching them (finding 77).
Sure: 10 units, 33 logs.
Noticed by: see finding 71.
Evidence: gpu-shape-time (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: gpu-shape-time 5501 ×1 (the slow state of finding 73).

### 11. A polygon's set-up: bit 28 stays clear for a time given by its first edge

**For a flat or semi-transparent triangle bit 28 comes back 24 + max(2, lg|dx|) + lg|dy| cycles after the last word. lg is the log2 rounded down, lg 0 = 0, and dx, dy is vertex 1 minus vertex 0 as sent. This is the same on both GPUs.** It holds for all 13,619 readings of 423 shapes; the largest miss is 0. Ten more rows, of shapes that reach out of the drawing area, agree too and aren't counted.

Shaded and textured triangles take longer, by an exact rule too:

```
bit 28's D = 24 + max(2, lg|dx|) + lg|dy|              dx, dy = vertex 1 less vertex 0;  lg = log2 rounded down, lg 0 = 0
           + 129 gouraud,  85 textured,  217 both
           + max(2, lg|dA1|) + bits(dA2)               dA1, dA2 = vertex 1's and vertex 2's A less vertex 0's
             A = red, or U if the triangle isn't gouraud;  bits(n) = binary digits of |n|, bits(0) = 0
```

The rule fits all 2,409 readings of 73 rows of gpu-shape-time3, 7, 8 and 9, on both GPUs; the largest miss is 0. Rows for 16x16:

| Kind | Bit 28 at D |
|---|---|
| Flat, semi or not | 28 |
| Textured, U span 0 / 15 / 64 / 255 | 115 / 116 / 119 / 120 |
| Gouraud, equal colours | 159 |
| Gouraud, red of vertex 1 differs by 8 / 32 / 128 | 160 / 162 / 164 |
| Gouraud, red of vertex 2 differs by 255 | 167 |
| Gouraud, green or blue differs by 255 | 159 / 159 |
| Gouraud and textured | 247 to 258 |

So only the first attribute (red, or U) adds a term of its size. Green, blue and V don't.
Explanation: a slow divider works out one slope after the other. Its time depends on the first quotient's size. Finding 57 shows the steps of 13 cycles.
Extended 2026-12-25: more shapes, semi-transparent ones, the SCPH-1000, and the rule for shaded and textured triangles.
Sure: 10 units, 585 logs.
Noticed by: games with many small polygons. There the set-up is longer than the drawing.
psx-spx: has set-up times by kind, without the edge term.
Evidence: gpu-shape-time5, 6, 18, 19, 21, 25, 28, 29, 30, 31, 32, 33, 38, 39 (1000 ×14, 1001 ×28, 5000 ×89, 5501 ×84, 5501 #2 ×42, 7001 ×84, 7501 ×56, 7502 ×14, 9001 ×28, 101 ×14); gpu-shape-time3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time7 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time8 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time9 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

### 74. New GPU: a triangle's rows, one after another, with a writer behind

**After its set-up a triangle is drawn outward from its leftmost vertex. Each row starts to count at the first pixel of the row before. A flat row makes 2 pixels a cycle, a shaded or textured one 1 pixel a cycle, and there are 2 cycles between rows. The writer can fall 24 cycles behind; then the making waits.**

```
L        = leftmost vertex (finding 63).  u(x) = (x - L.x) >> 1 for flat, x - L.x for shaded or textured
rows     : L is the top vertex    : down from L to the bottom
           L is the bottom vertex : up from the row above L to the top
           L is the middle one    : up from the row above L to the top, then down from L's row to the bottom
t        = 8.5 flat, 9 shaded or textured;  + 1.5 if L is not the top vertex;   free = -99
for each row (from = first pixel of the row before; L.x for the first row and for the start of the second walk):
    a row without a pixel:  t += 1 + max(0, u(l) - u(from)); next row        l = where its left edge is
    not the first row drawn: t += 2
    l, r   = first and last pixel;   make = u(r+1) - u(from);   before = u(l) - u(from)
    for each block of m = min(32, what is left) pixels of the row, b pixels in front of it:
        asked = last block ? t + make : t + before + (flat ? (b+m)/2 : b+m)
        if free - asked > 24:   t += free - asked - 24;   asked = free - 24
        free  = max(asked, free) + max(1, floor(m/2)) / 2 + (last block ? 4 : 0)
    t     += make
D = bit 28's D (finding 11) + max( free - 2, t - 3 )

semi-transparent flat:   D = bit 28's D + 7 + min(7, q of the first row) + sum over rows of ( 7 + q + 3.5 * floor(q/8) )
                         q = u(r+1) - u(l); a row without a pixel counts 1
```

| Kind | Shapes | Readings | Within 1 cycle | Within 2 | Within 5 | Largest miss |
|---|---|---|---|---|---|---|
| Flat, used to find it (time3, 4, 5) | 55 | 1,650 | 69% | 89% | 93% | 17 |
| Flat, held out | 249 | 7,278 | 80% | 97% | 98% | 22 |
| Gouraud | 83 | 2,430 | 94% | 95% | 96% | 17 |
| Textured, texels cached | 17 | 498 | 100% | 100% | 100% | 1 |
| Semi flat | 108 | 3,156 | 87% | 88% | 92% | 42 |
| Flat and gouraud: gpu-tri-grid, words spaced | 188 | 752 | 85% | 97% | 100% | 3 |
| Held out, words spaced, flat: six tests named gpu-tri- | - | 702 | 95% | 97% | 98% | 8 |
| The same, gouraud | - | 623 | 95% | 100% | 100% | 3 |
| The same, textured | - | 66 | 91% | 100% | 100% | 2 |

The six tests (2 to 640 wide, 1 to 24 tall, both slopes) came to the public after the law was made. Their words are stored a load apart, for which 5 cycles are taken off (finding 81). Their set-up is finding 11's rule.
`gpu-tri-grid` (8 to 319 wide, 1 to 16 tall) was held out at first. It showed that a row without a pixel pays for the way its edge moves. A triangle 319 wide and 1 tall takes 159 cycles longer for it if flat and 319 if gouraud: half its width, and its width. That line was then added; the shape-time rows did not change.
The misses are slivers: triangles 2 to 6 pixels wide and 64 or 128 tall whose left side slopes. They are up to 22 cycles off flat and 42 semi-transparent. On display lines and over a line start more is paid (findings 27 to 29): in the blanking a flat triangle pays 2 to 7 cycles for each display line it lasts, a semi-transparent one 22 to 26, a gouraud one next to none. The semi-transparent gouraud triangle is not covered.
Sure: 8 units, 758 logs. The buffer of 24 cycles and the split of the start are a fit, not something seen directly.
Noticed by: every 3D game's frame time.
Evidence: gpu-shape-time2, 3, 4, 5, 6, 18, 19, 21, 23, 28, 29, 30, 31, 32, 33, 38, 39 (5000 ×110, 5501 ×102, 5501 #2 ×51, 7001 ×102, 7501 ×68, 7502 ×17, 9001 ×34, 101 ×17); gpu-shape-time2, 3, 4, 6, 18, 20, 21, 22, 23, 28, 29, 41, 42, 45, 49, 50 (5000 ×103, 5501 ×96, 5501 #2 ×48, 7001 ×96, 7501 ×64, 7502 ×16, 9001 ×32, 101 ×16); gpu-shape-time2, 3, 6, 22, 42, 45 (5000 ×39, 5501 ×36, 5501 #2 ×18, 7001 ×36, 7501 ×24, 7502 ×6, 9001 ×12, 101 ×6); gpu-shape-time3, 4, 6, 20, 21, 25, 28, 29, 30, 31, 33, 38 (5000 ×77, 5501 ×72, 5501 #2 ×36, 7001 ×72, 7501 ×48, 7502 ×12, 9001 ×24, 101 ×12); gpu-tri-grid (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1); gpu-tri-edges (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-tri-height (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-tri-orient (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-tri-slope (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-tri-wide (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-tri-long (5501 #2 ×3, 7001 ×1, 101 ×1).
Left out: gpu-tri-long 7001 ×2, 101 ×2 (two runs each in which every row took exactly 1 cycle more, as with GP0(03h) = 1 (finding 73); the third run on each console fits the law); gpu-shape-time2, gpu-shape-time3, gpu-shape-time4, gpu-shape-time5, gpu-shape-time6, gpu-shape-time18, gpu-shape-time19, gpu-shape-time21, gpu-shape-time23, gpu-shape-time28, gpu-shape-time29, gpu-shape-time30, gpu-shape-time31, gpu-shape-time32, gpu-shape-time33, gpu-shape-time38, gpu-shape-time39 1000 ×17, 1001 ×34 (old GPU, finding 75); gpu-shape-time2, gpu-shape-time3, gpu-shape-time4, gpu-shape-time6, gpu-shape-time18, gpu-shape-time20, gpu-shape-time21, gpu-shape-time22, gpu-shape-time23, gpu-shape-time28, gpu-shape-time29, gpu-shape-time41, gpu-shape-time42, gpu-shape-time45, gpu-shape-time49, gpu-shape-time50 1000 ×16, 1001 ×32 (old GPU, finding 75); gpu-shape-time2, gpu-shape-time3, gpu-shape-time6, gpu-shape-time22, gpu-shape-time42, gpu-shape-time45 1000 ×6, 1001 ×12 (old GPU, finding 75); gpu-shape-time3, gpu-shape-time4, gpu-shape-time6, gpu-shape-time20, gpu-shape-time21, gpu-shape-time25, gpu-shape-time28, gpu-shape-time29, gpu-shape-time30, gpu-shape-time31, gpu-shape-time33, gpu-shape-time38 1000 ×12, 1001 ×24 (old GPU, finding 75); of these tests 5501 ×1 (the slow state of finding 73); of these tests 5501 ×1 (the slow state of finding 73); of these tests 5501 ×1 (the slow state of finding 73); rows of shapes that reach out of the drawing area (clip TL, clip TR), and triangles whose texture is too big for the cache, over 32x32 texels at 15 bits, 64x32 at 8 or 64x64 at 4 (698 readings, finding 78).

### 21. Triangles: the four basic sizes

**A flat triangle costs about half a cycle a pixel and a shaded one about one, plus some cycles a row.** Right triangles with equal legs, cycles from bit 28 to bit 26 on the SCPH-7001:

| Legs | Flat | Gouraud | Semi flat |
|---|---|---|---|
| 8 | 51 | 63 | - |
| 16 | 115 | 179 | 193 |
| 32 | 339 | 603 | - |
| 64 | 1,171 | 2,219 | 1,836 |

Finding 74 has the law behind these.
Corrected 2026-12-25: the old page's "1.9 cycles a row and 11 to 13 fixed" was a fit to these four sizes. It doesn't hold for thin shapes.
Sure: 10 units, 33 logs.
Evidence: gpu-shape-time3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: only the SCPH-7001's numbers are shown; the other new-GPU models agree, and the old GPU is in finding 75.

### 22. A sloped left edge costs time, a sloped right edge does not

**A row is counted from the row before's first pixel, so the pixels that the left edge moves are paid for. That makes most triangles with the slope on the left dearer than their mirror image. Narrow ones are cheaper with it.** New GPU:

| Triangle | 320x16 | 64x64 | 16x64 | 4x64 | 2x128 |
|---|---|---|---|---|---|
| Slope on the right: `(0,0) (W,0) (0,H)` | 1,438 | 1,201 | 457 | 330 | 609 |
| Slope on the left: `(0,0) (W,0) (W,H)` | 1,588 | 1,259 | 453 | 264 | 346 |
| The first one, bottom vertex sent first | 1,444 | 1,204 | 440 | 336 | 617 |

The left edge is rounded up, so the triangle with the slope on the left has fewer pixels (4x64: 100 against 160). That works against the longer walk, and which one wins depends on the width. With 64 rows:

| W | 15 | 16 | 17 | 31 | 32 | 33 | 60 | 63 | 64 | 65 | 66 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Slope on the right | 444 | 457 | 473 | 687 | 697 | 718 | 1,150 | 1,199 | 1,201 | 1,231 | 1,247 |
| Slope on the left | 408 | 453 | 441 | 662 | 718 | 698 | 1,174 | 1,193 | 1,259 | 1,229 | 1,277 |

The even widths from 32 on are dearer with the slope on the left, the odd ones up to 65 aren't. Finding 74's law gives these differences within 5 cycles, from 15 pixels wide on.
On the old GPU the three read 1,488, 1,563 and 1,496 at 320x16. At 64x16 the first two are equal there, 398 and 398. A row without a pixel costs one cycle and the walk to where its edge is.
Corrected 2026-12-25: the old page put a row without a pixel at 0.3 cycles. With finding 74's law it is 1 for such a sliver. The old page also said the left slope costs more in general; it had only the wide shapes. A first form of this page put the border at triangles as wide as high.
Sure: 10 units, 121 logs.
Noticed by: nothing alone.
Evidence: gpu-shape-time5 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time19 (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time28 (5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time29 (5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: gpu-shape-time19 1000 ×1, 1001 ×2 (old GPU; the table by width is for the new one); gpu-shape-time28 1000 ×1, 1001 ×2 (the same); gpu-shape-time29 1000 ×1, 1001 ×2 (the same).
### 75. Old GPU: simpler laws, exact for nearly every shape

**The old GPU (SCPH-1000, 1001) has no writer behind it. Each row costs a fixed time plus its pixels.**

```
flat rectangle       D = 10 + H * ( 6 + floor(W/2) )
semi or mask-checked D = 10 + H * ( 6 + ceil(1.5 * W) )
fill                 D = 10 + H * ( 7 + ceil(W/16) )
copy                 D =  2 + H * ( 1.5 * W' + 13 * ceil(W'/128) - 2 )      W' = W rounded up to even
triangle             D = bit 28's D (finding 11) + 4 (not if the leftmost vertex is a top one and the top edge is level)
                         + sum over rows of ( max(6, 1 + walk) + draw )     a row without a pixel: 1
     walk = u(l) - u(from),  the same rows, l and u as in finding 74
     draw = flat: u(r+1) - u(l)        shaded or textured (cached): n pixels        semi and shaded: 3 * n
            semi flat: 3 for each pair touched, 1 less if the last pair's second pixel is not drawn
sprite, cached       D =  9 + H * ( 6 + floor(W/2) )                                       fetched: finding 77
line                 D = 23 + r0 + sum over the other rows of max( 6 + r, 1 + 2 * r )       r = pixels on the row
```

| Law | Shapes | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|---|
| Flat rectangle | 62 | 186 | 99% | 6 |
| Semi rectangle | 86 | 258 | 100% | 7 |
| Fill | 7 | 21 | 100% | 0 |
| Copy | 17 | 51 | 94% | 37 |
| Flat triangle | 304 | 912 | 99% | 10 |
| Gouraud triangle | 82 | 246 | 96% | 4 |
| Semi triangle | 83 | 249 | 99% | 2 |
| Semi gouraud triangle | 20 | 60 | 90% | 4 |
| Flat line | 78 | 234 | 100% | 1 |
| Held out: all rectangles, fills and copies of gpu-wh, gpu-whv, gpu-whv2 | - | 3,951 | 100% | 0 |

For each display line start that falls into a drawing, a flat triangle pays 37 to 41 cycles more and a semi rectangle 39 to 51, in the picture and in the blanking alike. The copy that misses by more has such a start in it. The picture itself costs the old GPU nothing (finding 26).
Corrected 2026-12-25: a first form of this page left out the 4 for every triangle with a level edge at its leftmost vertex. It is left out only if that edge is the top one.
Sure: 2 units, 123 logs. Two consoles, an SCPH-1000 and an SCPH-1001.
Noticed by: a game that runs at full speed on one console and drops frames on an early one. Semi-transparency costs the old GPU three times what a flat pixel costs.
psx-spx: gives the copy's 1.5 cycles a pixel. nocash's remark that old GPUs run at about 60% of the speed is not one number: it depends on the shape.
Evidence: gpu-shape-time, 18, 24, 26 (1000 ×4, 1001 ×8); gpu-shape-time, 24, 34, 35, 36, 37 (1000 ×6, 1001 ×12); gpu-shape-time, 2 (1000 ×2, 1001 ×4); gpu-shape-time2, 26, 27 (1000 ×3, 1001 ×6); gpu-shape-time2, 3, 4, 5, 6, 18, 19, 21, 23, 28, 29, 30, 31, 32, 33, 38, 39 (1000 ×17, 1001 ×34); gpu-shape-time2, 3, 4, 6, 18, 20, 21, 22, 23, 28, 29, 41, 42, 45, 49, 50 (1000 ×16, 1001 ×32); gpu-shape-time3, 4, 6, 20, 21, 25, 28, 29, 30, 31, 33, 38 (1000 ×12, 1001 ×24); gpu-shape-time3, 6, 20, 41, 42, 45, 49, 50 (1000 ×8, 1001 ×16); gpu-shape-time11, 60, 61, 62, 64 (1000 ×5, 1001 ×10); gpu-wh, gpu-whv, gpu-whv2 (1000 ×3, 1001 ×6).
Left out: gpu-shape-time, gpu-shape-time18, gpu-shape-time24, gpu-shape-time26 5000 ×26, 5501 ×24, 5501 #2 ×12, 7001 ×24, 7501 ×16, 7502 ×4, 9001 ×8, 101 ×4 (new GPU, findings 71 to 76); gpu-shape-time, gpu-shape-time24, gpu-shape-time34, gpu-shape-time35, gpu-shape-time36, gpu-shape-time37 5000 ×37, 5501 ×36, 5501 #2 ×18, 7001 ×36, 7501 ×24, 7502 ×6, 9001 ×12, 101 ×6 (new GPU, findings 71 to 76); gpu-shape-time, gpu-shape-time2 5000 ×14, 5501 ×12, 5501 #2 ×6, 7001 ×12, 7501 ×8, 7502 ×2, 9001 ×4, 101 ×2 (new GPU, findings 71 to 76); gpu-shape-time2, gpu-shape-time26, gpu-shape-time27 5000 ×19, 5501 ×18, 5501 #2 ×9, 7001 ×18, 7501 ×12, 7502 ×3, 9001 ×6, 101 ×3 (new GPU, findings 71 to 76); gpu-shape-time2, gpu-shape-time3, gpu-shape-time4, gpu-shape-time5, gpu-shape-time6, gpu-shape-time18, gpu-shape-time19, gpu-shape-time21, gpu-shape-time23, gpu-shape-time28, gpu-shape-time29, gpu-shape-time30, gpu-shape-time31, gpu-shape-time32, gpu-shape-time33, gpu-shape-time38, gpu-shape-time39 5000 ×110, 5501 ×102, 5501 #2 ×51, 7001 ×102, 7501 ×68, 7502 ×17, 9001 ×34, 101 ×17 (new GPU, findings 71 to 76); gpu-shape-time2, gpu-shape-time3, gpu-shape-time4, gpu-shape-time6, gpu-shape-time18, gpu-shape-time20, gpu-shape-time21, gpu-shape-time22, gpu-shape-time23, gpu-shape-time28, gpu-shape-time29, gpu-shape-time41, gpu-shape-time42, gpu-shape-time45, gpu-shape-time49, gpu-shape-time50 5000 ×103, 5501 ×96, 5501 #2 ×48, 7001 ×96, 7501 ×64, 7502 ×16, 9001 ×32, 101 ×16 (new GPU, findings 71 to 76); gpu-shape-time3, gpu-shape-time4, gpu-shape-time6, gpu-shape-time20, gpu-shape-time21, gpu-shape-time25, gpu-shape-time28, gpu-shape-time29, gpu-shape-time30, gpu-shape-time31, gpu-shape-time33, gpu-shape-time38 5000 ×77, 5501 ×72, 5501 #2 ×36, 7001 ×72, 7501 ×48, 7502 ×12, 9001 ×24, 101 ×12 (new GPU, findings 71 to 76); gpu-shape-time3, gpu-shape-time6, gpu-shape-time20, gpu-shape-time41, gpu-shape-time42, gpu-shape-time45, gpu-shape-time49, gpu-shape-time50 5000 ×51, 5501 ×48, 5501 #2 ×24, 7001 ×48, 7501 ×32, 7502 ×8, 9001 ×16, 101 ×8 (new GPU, findings 71 to 76); gpu-shape-time11, gpu-shape-time60, gpu-shape-time61, gpu-shape-time62, gpu-shape-time64 5000 ×11, 5501 ×10, 5501 #2 ×15, 7001 ×10, 7501 ×20, 7502 ×5, 9001 ×6, 101 ×5 (new GPU, findings 71 to 76); gpu-wh, gpu-whv, gpu-whv2 5501 ×3, 5501 #2 ×9, 7001 ×1, 7501 ×12, 7502 ×6, 101 ×3 (new GPU, findings 71 to 76); 165 rows of the held-out tests that last 1,350 cycles or more by the law.

### 76. New GPU: lines

**A row with r pixels costs 2 + 2r. All rows together cost at least 4.5 each. A level line is written like a rectangle's row.**

```
r0, r1 ... = pixels on each row, in drawing order (finding 66)
level :  free = 0;  for each block k of n = min(32, W - 32k) pixels:
             free = max( 26 + 32k + n, free ) + (k = 0 ? 2 : 0) + floor(n / 4)
         D = free
else  :  D = 27 + r0 + max( sum over the other rows of (2 + 2*r),  4.5 * (rows - 1) ) + floor( min(32, r_last) / 4 )
gouraud: 62 more, all of it set-up
```

| Test | Shapes | Readings | Within 1 cycle | Within 2 | Largest miss |
|---|---|---|---|---|---|
| gpu-shape-time11, 60, 61, 62, 64 | 78 | 1,405 | 98% | 98% | 6 |

The least of 4.5 is for the line as a whole: where rows of 1 and of 2 pixels alternate, a long row pays for the short one next to it. Not used to find the law: `64,48` of gpu-shape-time58 reads 253 (law 252), and the 21 lines of the polled gpu-lines read 76 to 107 over it from end to end, which is the poll loop. In the table's tests only two lines miss: `128,1` reads 228 (law 231) and `255,3` 504 (law 510).
A steep line (one pixel a row) costs 4.5 a row. The direction doesn't matter. A semi-transparent level line costs 3 to 5 cycles more in all, but a steep one costs about 7.5 a row: a line of `16,64` takes 512 instead of 317, because every row needs its own read-back. `16,64` is dx, dy.
Sure: 8 units, 132 logs. The table's tests found the law and checked it.
Noticed by: wire frames and line-drawn text.
psx-spx: 2 cycles a pixel off the level and 2 a row, 2.5 a row from 45 degrees on and 5.5 with semi-transparency. That makes the 4.5 and 7.5 a row found here.
Evidence: gpu-shape-time11, 60, 61, 62, 64 (5000 ×11, 5501 ×10, 5501 #2 ×15, 7001 ×10, 7501 ×20, 7502 ×5, 9001 ×6, 101 ×5); gpu-shape-time58 (5000 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-lines (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: gpu-shape-time11, gpu-shape-time60, gpu-shape-time61, gpu-shape-time62, gpu-shape-time64 1000 ×5, 1001 ×10 (old GPU, finding 75); gpu-shape-time58 1000 ×1, 1001 ×2 (old GPU, finding 75); gpu-lines 1000 ×1, 1001 ×2 (old GPU, finding 75); gpu-lines 5501 ×1 (the slow state of finding 73).

### 36. Line cost by slope

**A line 32 pixels across costs more with each row it crosses, up to 45 degrees; a steeper line costs by its height alone.** D for a flat line of dx = 32:

| dy | New GPU | Old GPU |
|---|---|---|
| 0 | 68 | 56 |
| 1 | 83 | 73 |
| 4 | 98 | 89 |
| 8 | 107 | 104 |
| 16 | 124 | 152 |
| 24 | 141 | 200 |
| 32 | 173 | 248 |

At 32 across the old GPU is cheaper up to 8 rows and dearer from 12 on (12 rows: 116 new, 128 old). At other widths that point lies elsewhere: a line 16 across and 8 down reads 76 and 88, one 64 across and 16 down 187 and 184. The laws are in findings 75 and 76. They replace the old page's loose fit.
Extended 2026-12-25: exact laws, and the SCPH-1000.
Sure: 10 units, 33 logs.
Noticed by: see finding 76.
Evidence: gpu-shape-time11 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

### 37. A line's set-up

**Bit 28 comes back at D = 17 after a flat line and at 79 after a gouraud one, on both GPUs. The gouraud line then draws like a flat one.** The difference of 62 cycles is all that shading costs a line.
Sure: 10 units, 33 logs.
Noticed by: nothing known.
Evidence: gpu-shape-time3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

### 32. New GPU: a VRAM to VRAM copy, by width

**A copy goes in blocks of 128 pixels a row. A block of n pixels costs ceil(19 + 1.25n) cycles up to 32 pixels and ceil(22 + 35n/32) from 48 on. Every further block of a row costs 2 more.**

```
D = 3 + H * ( sum over the row's blocks of c(n)  +  2 * (blocks - 1) )       W rounded up to even
c(n) = ceil(19 + 1.25 n)   n = 2 ... 32          c(n) = ceil(22 + 35 n / 32)   n = 48 ... 128
```

| Pixels in the block | 2 | 4 | 8 | 16 | 32 | 48 | 64 | 96 | 128 |
|---|---|---|---|---|---|---|---|---|---|
| Cycles | 22 | 24 | 29 | 39 | 59 | 75 | 92 | 127 | 162 |

| Test | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|
| gpu-shape-time family, 18 shapes | 525 | 100% | 2 |
| Held out: gpu-wh, gpu-whv, 1 to 128 wide, 1 to 64 rows | 1,401 | 99.9% | 3 |
| gpu-whv with GP0(03h) = v from 1 to 15; the law plus v a row (finding 73) | 495 | 100% | 0 |

The table is for copies shorter than a display line. The widths measured are 1 to 4, 6, 8, 12, 16, 24, 32, 48, 64, 96 and 128, and of several blocks 160, 192, 224, 256, 320, 384 and 512. So from 33 to 47 even the kind of law isn't known. Where the source and the target lie doesn't matter. A copy that lasts several display lines pays 0 to 15 cycles for each.
Explanation: the GPU reads a whole block of up to 128 pixels and then writes it. If so, a copy that overlaps itself to the right repeats pixels only from one block to the next. No public test checks such a copy.
Corrected 2026-12-25: the old page had a table of polled times for 32 rows. This is exact. A first form of this page counted the readings with GP0(03h) set among the held-out ones without saying that they need v a row more.
Sure: 8 units, 111 logs.
Noticed by: games that move the screen or many small tiles by copy.
psx-spx: the dev text has 1.26 cycles a pixel and 21 for each started 128 pixels of a row.
Evidence: gpu-shape-time2, 26, 27 (5000 ×19, 5501 ×18, 5501 #2 ×9, 7001 ×18, 7501 ×12, 7502 ×3, 9001 ×6, 101 ×3); gpu-wh, gpu-whv (5501 ×2, 5501 #2 ×6, 7001 ×1, 7501 ×8, 7502 ×4, 101 ×2).
Left out: gpu-shape-time2, gpu-shape-time26, gpu-shape-time27 1000 ×3, 1001 ×6 (old GPU, finding 75); of these tests 5501 ×1 (the slow state of finding 73); of these tests 5501 ×2 (the slow state of finding 73); gpu-wh, gpu-whv 1000 ×2, 1001 ×4 (old GPU, finding 75); 216 rows of 1,350 cycles or more by the law.

### 33. Old GPU: a copy's row

**1.5 cycles a pixel, 13 for each block of 128 pixels started, less 2.** A copy of one row takes 25 cycles at 8 pixels, 109 at 64, 205 at 128 and 820 at 512. An odd width costs as the next even one. The law and its check are in finding 75.
Extended 2026-12-25: an SCPH-1000 reads the same.
Sure: 2 units, 4 logs.
Noticed by: see finding 32.
Evidence: gpu-shape-time73 (1000 ×1, 1001 ×3).
Left out: gpu-shape-time73 5000 ×1, 5501 ×1, 5501 #2 ×1, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×1, 101 ×1 (new GPU, finding 32).

### 34. A copy with the mask check on costs more

**With GP0(E6h) bit 1 set, the old GPU pays one cycle more for each pixel, the new GPU about a quarter of one.** Extra cycles for a copy of one row:

| Pixels | New GPU | Old GPU |
|---|---|---|
| 8 | 5 | 8 |
| 16 | 7 | 16 |
| 32 | 6 | 32 |
| 64 | 15 | 64 |
| 128 | 29 | 128 |
| 512 | 125 | 512 |

Rows add up: 16x16 pays 112 on the new GPU and 128x8 pays 232.
Extended 2026-12-25: more units.
Sure: 10 units, 14 logs.
Noticed by: a game that copies with the mask check left on.
psx-spx: has 1.5 and 2.5 cycles a pixel for the old GPU, which agrees. Its figure for the new GPU, 1.5 a pixel, agrees below 16 pixels only: at 64 it would be 62 cycles more, and we read 15.
Evidence: gpu-shape-time73 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×1, 5501 #2 ×1, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×1, 101 ×1).

### 24. Big drawings, old against new

**The old GPU needs 1.0 to 3 times as long as the new one, by kind.** 256x256 with the display switched off, polled (steps of about 45 cycles) and counted from the command's first word, so about 40 cycles more than D, fastest of four. The starts aren't tied to the frame, so the fastest is the luckiest place. On the new GPU this isn't a time without the picture (finding 91):

| Drawing | New GPU | Old GPU |
|---|---|---|
| Fill | 6,069 | 6,109 |
| Flat rectangle | 33,890 | 35,067 |
| Semi rectangle | 54,494 | 101,879 |
| Copy | 88,254 | 106,593 |

Right triangles with legs of 128 in the vertical blanking:

| Triangle | New GPU | Old GPU |
|---|---|---|
| Flat | 4,415 | 4,976 |
| Gouraud | 8,685 | 9,350 |
| Semi flat | 6,709 | 13,462 |
| Semi gouraud | 8,745 | 26,192 |
| 15-bit textured, 1:1 | 27,500 | 36,410 |
| 4-bit textured, 1:1 | 12,805 | 14,894 |

Extended 2026-12-25: more units.
Sure: 11 units, 78 logs.
Noticed by: frame rates of heavy scenes on early consoles.
Evidence: gpu-scanout (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); gpu-shape-time17 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×6, 101 ×1).

### 25. A quad's second half hides its set-up under the first half's drawing

**A quad is two triangles. The set-up of the second starts while the first is still being drawn, so a quad takes less than its two halves alone.** Flat:

| Quad | D, new GPU | Bit 28 | One half alone | D, old GPU | One half alone |
|---|---|---|---|---|---|
| 16x16 | 248 | 132 | 143 | 352 | 188 |
| 64x64 | 2,391 | 1,190 | 1,201 | 2,889 | 1,438 |

Bit 28 comes back when the second half's set-up is done, about when the first half's drawing ends. From there on the second half takes what it takes alone:

```
D(quad) = the quad's bit 28 + D(second half alone) - bit 28's D (second half alone)
```

On the new GPU this holds within 5 cycles for flat quads of 16x16, 64x16, 16x64, 64x64 and 320x16. **It is too short for three of the four narrowest:**

| Flat quad, new GPU | D | Bit 28 | The rule | First half alone, D | Second half alone, D and bit 28 | D by the first half |
|---|---|---|---|---|---|---|
| 4x64 | 553 | 265 | 499 | 330 | 266, 32 | 553 |
| 2x128 | 915 | 542 | 858 | 609 | 349, 33 | 914 |
| 4x64, cut along the other diagonal | 553 | 237 | 537 | 264 | 332, 32 | 553 |
| 2x128, cut along the other diagonal | 927 | 348 | 928 | 346 | 613, 33 | 915 |
| 16x64 | 838 | 420 | 836 | 457 | 450, 34 | 862 |

In the first three bit 28 comes back 27 to 67 cycles before the first half's drawing is done, so counting from it gives too little. Counting from the first half's end, less the 11 of finding 80, fits them within 1 cycle (last column). **So the quad is done at the later of the two times.** That fits 11 of the 12 flat quads measured within 5 cycles. It looks as if the GPU works out the rows ahead of its writes, and the second half's rows wait behind the first half's. Only 16x64 is done 24 sooner than that: there bit 28 is early by 37, and the rule is right. Why is open. On the old GPU the rule is exact for all four (2x128: 1,379, by the rule 1379 with a second half of 550). A quad that takes longer than a line reads about 40 more, one pause of finding 28.
For 4-bit textured quads the rule holds within 1 cycle for 97% of 516 readings in the shape of a kite (gpu-tex-join4, 5, 7, 8, 9; largest miss 6). For upright rectangles sent as quads there are only 2 and 4 rows, 40 and 96 wide (gpu-tex-join4). At 40 the rule is 0 cycles off (8 readings). At 96 the quad takes 13 to 16 cycles longer (8 readings): rows of 96 texels at 4 bits don't fit the cache, so what is still in it when a half starts isn't the same as for the half alone. So the cycles that a quad saves are its second set-up. When exactly the quad's bit 28 comes is in finding 80.
Extended 2026-12-25: the rule, and finding 80.
Corrected 2026-12-25: a first form of this page gave the rule without the narrow quads, where it is up to 57 cycles short.
Sure: 10 units, 119 logs.
Noticed by: nearly every game with polygons, since most draw quads.
Evidence: gpu-shape-time3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time4 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time5 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-tex-join4, 5, 7, 8, 9 (7001 ×10, 101 ×10).

### 80. When a textured quad's bit 28 comes back, and how much its join hides (SCPH-7001 and 101)

**For a 4-bit textured kite whose first corner is its top one, bit 28 comes back at the later of two times: when both set-ups could be done one after the other, less 5, or when the first half's drawing ends. If the first corner comes after the last one, it comes earlier.**

```
quad's bit 28 = max( S1 + S2 - 5,  D1 ) + c       S1, S2 = bit 28's D of each half alone;  D1 = D of the first half alone
```

| Corners sent in the order | c | Hidden, 64 wide, M = 8 |
|---|---|---|
| kites, top corner first (gpu-tex-join4, 5, 7, 8) | -2 to 2 | - |
| kites, bottom corner first (gpu-tex-join7, 8) | -9 to 0 | 86 to 136 |
| top, left, right, bottom (gpu-tex-join9) | 1 | 126 |
| top, right, left, bottom | 1 | 126 |
| bottom first | -9 to -3 | 130 - 136 |
| on its side, left corner first | -4 | 124 - 126 |
| on its side, right corner first | -63 to -9 | 132 - 180 |

Among the bottom-first kites 64 wide the least, 86, is hidden when the first half is a single row; with two rows or more it is 129 to 136.
An upright rectangle sent as a quad (gpu-tex-join4) fits at 40x2 and 40x4, 0 and -3 off. At 96x2 and 96x4 bit 28 comes 13 and 21 later: a row of 96 texels doesn't fit the cache.
"Hidden" is D of half one + D of half two - D of the quad. Less than that is hidden if the first half M rows tall is short:

| M | Hidden at 64 wide (gpu-tex-join4) |
|---|---|
| 1 | 44 |
| 2 | 78 |
| 4 | 125 |
| 8 | 126 |
| 16 | 127 |

For other kinds only finding 25's sizes were timed. There c is -11 for a flat quad of 16x16 and 64x64 (more for narrow ones, finding 25), -5 for a gouraud one of 16x16 and -3 for a 15-bit textured one on the new GPU. On the old it is 3 or 4 for flat and textured ones and 1 or 2 for the gouraud one.
Corrected 2026-12-25: a first form of this page gave the rule for every quad. It holds for kites.
Sure: 2 units, 20 logs. Only 4-bit textures. Their texels are cached, but for the rectangles 96 wide.
Noticed by: the time of a scene made of small textured quads.
Evidence: gpu-tex-join4, 5, 7, 8, 9 (7001 ×10, 101 ×10).

### 20. The cost of one primitive in a linked list

**In a list a primitive costs about the longer of two times: its own drawing, within 20 cycles, or its set-up plus 17 to 27 for its packet.** The drawing decides for flat, semi-transparent and textured triangles, for quads, rectangles and sprites. The set-up decides for lines and for the gouraud-textured triangle, which is why those cost the same on both GPUs. On the new GPU it decides for the gouraud triangle too. Cycles for each primitive, from the slope between 16 and 32 in one DMA2 list with one primitive a node (each length the fastest of 24 runs):

| Primitive | New GPU | Old GPU |
|---|---|---|
| Flat triangle legs 8 | 42.5 | 71.8 |
| Flat triangle legs 16 | 105.8 | 168.9 |
| Semi flat triangle legs 16 | 180.7 | 314.8 |
| Gouraud triangle legs 16 | 190.9 | 242.8 |
| Textured triangle legs 16 | 180.4 | 243.9 |
| Gouraud and textured triangle legs 16 | 281.1 | 281.6 |
| Flat quad 16x16 | 219.1 | 339.2 |
| Flat rectangle 16x16 | 174.3 | 239.0 |
| Semi rectangle 16x16 | 298.8 | 500.3 |
| Sprite 16x16 | 173.8 | 238.5 |
| Flat line 16 | 35.0 | 34.1 |
| Gouraud line 16 | 97.5 | 97.5 |

A flat triangle with legs of 8 costs 42.5 in a list. Alone it takes 78 to finish (91 on the old GPU, where the list needs 71.8).
Extended 2026-12-25: more units.
Corrected 2026-12-25: the old page said that the set-up decides for all of them. That holds for 4 of the 12 rows at most.
Sure: 10 units, 66 logs.
Noticed by: scenes with thousands of small polygons.
Evidence: gpu-dmastream (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

### 55. The smallest rectangles cost a list node, not their drawing

**One node a rectangle, a 1x1 costs 27.6 cycles on the new GPU, a 4x4 31.2, an 8x8 62.0.** Cycles for each, from the slope between 8 and 32 in a list (each length the fastest of 24 runs):

| Rectangle | New GPU | Old GPU |
|---|---|---|
| 1x1 68h | 27.6 | 27.6 |
| 1x1 semi 6Ah | 28.7 | 27.6 |
| 1x1 textured 6Dh | 27.9 | 27.5 |
| 1x1 60h | 29.7 | 29.7 |
| 4x4 60h | 31.2 | 43.0 |
| 16x1 60h | 30.0 | 29.7 |
| 1x16 60h | 72.7 | 108.8 |
| 8x8 70h | 62.0 | 91.3 |
| 8x8 semi 72h | 88.3 | 157.2 |
| 8x8 textured 75h | 62.0 | 91.3 |

Corrected 2026-12-25: it was one console. The numbers hold on all new-GPU models, and the old GPU's are new.
Sure: 7 units, 13 logs.
Noticed by: particle effects drawn as dots.
Evidence: gpu-dmastream5 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

## Drawing that shows nothing

### 53. A triangle's rows outside the drawing area: 1 cycle each, and which ones are paid

**A triangle is walked from its leftmost vertex (finding 74). A row above, below or beside the drawing area costs 1 cycle. The walk stops when it has passed the area.** So with the leftmost vertex on top, the rows above the area are paid and the rows below are not. With it at the bottom it is the other way round. With it in the middle there are two walks, and each stops by itself.

```
words back to back, new GPU (the old one is 2 cycles faster):
nothing drawn, not left of the area:   D = bit 28's D (finding 11) + 6 + rows paid
rectangle: walked down;                D = 16 + rows paid (rows below the area: none)
```

D for shapes 128 wide and 16 or 128 rows high, wholly outside, words back to back (`gpu-outside`):

| Where | Triangle, H 16 / H 128 | Rectangle, H 16 / H 128 |
|---|---|---|
| Right | 51 - 53 / 163 - 165 | 30 - 32 / 142 - 144 |
| Above | 51 - 53 / 163 - 165 | 30 - 32 / 142 - 144 |
| Below | 35 - 37 / 35 - 37 | 14 - 16 / 14 - 16 |
| Left | 115 - 117 / 227 - 229 | 94 - 96 / 206 - 208 |

The second value of a range is the new GPU; the old one is 2 cycles faster. The row costs 1.00 for every kind: flat, semi, gouraud, textured, rectangle (`gpu-outside2`). That test and `gpu-outside3` load each word before they store it, so their times are shorter by 3 cycles (triangles) or 4 (rectangles; finding 81): 48 - 50 for the flat triangle on the right where the table has 51 - 53. The cost of a row is the same. A flat quad has two triangles and so pays about 2 cycles a row beside the area, 69 - 73 at 16 rows and 283 - 289 at 128 on the right. Above and below the area only one of the two pays, about 1 a row.
One case doesn't fit: a flat triangle from X = 900 to 1028, right of an area that ends at 511, pays no rows at all (31 at any height).
Extended 2026-12-25: it was one console. Both GPUs do the same. A first form of this page mixed the two ways to store the words.
Sure: 7 units, 41 logs.
Noticed by: games that send geometry outside the screen without clipping it. It is cheap, but not free.
psx-spx: the dev text has 0.7 to 1.3 cycles a row and no direction.
Evidence: gpu-outside (1000 ×1, 1001 ×2, 5501 #2 ×5, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside3 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 54. Left of the drawing area, the width is paid once a triangle

**A primitive that lies wholly left of the area pays W/2 cycles more if it is flat, or W if it is gouraud or textured, once for each walk that has a row level with the area. A rectangle of any kind pays W/2.** A flat quad has two walks and pays W in all: 128 wide it reads 413 - 417 on the left and 283 - 289 on the right. A gouraud-textured one (3Ch) pays W only once, 738 - 743 against 598 - 603; probably the second half's share hides under its set-up. A shape above and left of the area pays nothing for its width (51 - 53 as on the right, 115 - 117 on the left). The distance from the area doesn't matter: a flat triangle 128 wide reads 115 - 117 next to the area and 512 pixels away. Right of the area nothing is paid. A triangle whose leftmost vertex is the middle one has two walks and pays twice.

The table is from `gpu-outside3`, whose words are spaced. Back to back a triangle takes 3 cycles more and a rectangle 4 (finding 81).

| 16 rows, wholly left | W = 16 | 64 | 256 |
|---|---|---|---|
| Rectangle | 34 - 36 | 58 - 60 | 154 - 156 |
| Flat triangle | 53 - 55 | 79 - 81 | 177 - 179 |
| Gouraud triangle | 192 - 194 | 242 - 244 | 436 - 438 |

Extended 2026-12-25: it was one console. Both GPUs do the same.
Corrected 2026-12-25: a first form of this page said once for the whole shape, which a flat quad doesn't do.
Sure: 7 units, 41 logs.
Noticed by: as finding 53.
Evidence: gpu-outside (1000 ×1, 1001 ×2, 5501 #2 ×5, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-outside3 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 60. A primitive cut by the left edge pays for the hidden part once

**A 128x64 shape with d pixels hidden on the left pays d/2 cycles (rectangle, flat triangle with an upright left side) or d (gouraud or textured triangle), once, and then only for what it draws.** Hidden pixels on the right cost nothing, but rows are made of pairs of pixels counted from the shape's own left side, and a pair with one hidden pixel is paid whole. A triangle whose left side slopes pays nothing extra, because its walk already covers the hidden part (finding 22). All times here are for spaced words: 4 or 5 cycles less than back to back (finding 81).

| Rectangle, d hidden | 0 | 8 | 32 | 64 | 96 | 120 |
|---|---|---|---|---|---|---|
| Left side, new GPU | 4,254 | 3,994 | 3,243 | 2,237 | 1,223 | 461 |
| Right side, new GPU | - | 3,995 | 3,227 | 2,202 | 1,175 | 433 |
| Left side, old GPU | 4,565 | 4,311 | 3,518 | 2,509 | 1,461 | 705 |

A 16x16 shape cut by a pixel count that isn't even (`gpu-clip-edge`; D, new GPU, whole and with that many columns left):

| Shape | Whole | 11 columns, right side cut | 8 columns | 11 columns, left side cut |
|---|---|---|---|---|
| 4-bit sprite 65h | 177 | 144 | 111 | 147 |
| The same semi-transparent 67h | 314 | 225 | 191 | 243 |
| Flat semi rectangle 62h | 316 | 227 | 193 | 245 |

Read off the first table: with 8 columns left the opaque rectangle takes 461 cycles when the left side is cut, which is the law of finding 71 for 8x64 (406), and 60 for the 120 hidden pixels, less 5. When the right side is cut it takes 433, half a cycle a row more than the law. The semi-transparent rectangle does the same, 753 against 720 (finding 72's 725, less 5 for spaced words). That is the place and not the cut: these 8 columns lie at X = 504, finding 59's exception. With 32 columns or more left, and on the old GPU, there is no such extra.
With 11 columns left the flat semi rectangle pays for 12: 16 rows cost 227 - 193 = 34 more than with 8, which is 2 pairs a row. On the old GPU it is 390 against 294, 2 pairs too. The same 11 columns cost it more when the left side is cut, 245 against 227, about a cycle a row; why isn't known.
Extended 2026-12-25: it was one console; the pairs are new.
Corrected 2026-12-25: a first form of this page left the extra for 8 columns open and said that the semi-transparent rectangle doesn't have it.
Sure: 7 units, 17 logs.
Noticed by: as finding 53.
Evidence: gpu-outside5 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-clip-edge (1001 ×1, 7001 ×1, 7501 ×1, 101 ×1).

### 57. A polygon without area draws nothing and pays 13 cycles more for each gradient

**A polygon whose corners lie on one point, row, column or diagonal draws no pixel. It pays its usual set-up (finding 11) and 13 cycles more for each gradient: 6 for colours, 4 for texture coordinates.** D for a polygon on one point, inside the area:

(The test loads each word before it stores it. With words back to back the triangles take 3 cycles more.)

| Kind | New GPU | Old GPU |
|---|---|---|
| Flat triangle | 23 | 23 |
| Semi triangle | 23 | 23 |
| Gouraud triangle | 240 | 240 |
| Textured triangle | 170 | 170 |
| Gouraud and textured triangle | 380 | 380 |
| Flat quad | 36 - 37 | 33 - 37 |
| Gouraud quad | 460 - 462 | 459 - 464 |
| Textured quad | 316 - 319 | 316 - 319 |
| Gouraud and textured quad | 729 - 733 | 731 - 732 |

For the five triangles there is an exact rule, on both GPUs, with bit 28's D from finding 11:

```
words back to back    D = bit 28's D + 13 for each gradient       0 gradients flat, 6 gouraud, 4 textured, 10 both
this test's words     3 cycles less
```

Triangles without height, back to back, say the same. `gpu-tri-height`'s are 0 to 2 cycles over the rule (flat 0, textured 1, gouraud 2), and `gpu-outside`'s flat one of 128x0 takes 31, which is bit 28's D.
A quad pays for both halves, less a few cycles. Outside the area and at any distance the times are the same (`gpu-degen2`). If all its colours are equal (or all its texture coordinates, if it has no colours), this test's triangle reads 8 cycles less. That is finding 11's part for the first attribute, 10 for this test's values against 2.
psx-spx: has "about 460 cycles for a gouraud quad", which is this.
Extended 2026-12-25: it was one console. All read the same, old GPU included. A first form of this page gave the 3 cycles of the spaced words as a part of the rule.
Sure: 7 units, 41 logs.
Noticed by: a program that measures the GPU with empty polygons, and games that send flat-edge polygons that collapse.
Evidence: gpu-degen (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-degen2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-tri-height (5501 #2 ×1, 7001 ×1, 101 ×1); gpu-outside (5501 #2 ×5, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).
Left out: gpu-outside 1000 ×1, 1001 ×2 (old GPU, finding 53).

### 58. A line outside the area walks like a triangle

**A line is walked from its left end to its right end, an upright one from its second point. A step that draws nothing costs 1 cycle if it goes to a new row, and 1 more if it goes one column to the right while still left of the area. The walk stops when it has passed the area.** So an upright line on the left pays 1 a row like one on the right, since it changes no column. A level line above or below the area isn't walked at all, whatever part of it lies on the left. Lines 128 long, flat, words spaced (finding 81):

| Line | Left | Right | Above | Below |
|---|---|---|---|---|
| Level | 148 - 150 | 20 - 22 | 20 - 22 | 19 - 21 |
| Upright, first point on top | 149 - 151 | 147 - 149 | 20 - 22 | 146 - 148 |
| Upright, first point at the bottom | 148 - 150 | 147 - 149 | 147 - 149 | 19 - 21 |
| Diagonal, down to the right | 275 - 277 | 147 - 149 | 147 - 149 | 19 - 21 |

A gouraud line reads 61 more in each cell, all of it set-up. For a visible line with words back to back it's 62 (finding 37).
Extended 2026-12-25: it was one console.
Corrected 2026-12-25: a first form of this page had an upright line on the left pay for each row and each pixel.
Sure: 7 units, 13 logs.
Noticed by: nothing known.
Evidence: gpu-outside4 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 52. In 480i with GP0(E1h) bit 10 clear, a drawing pays only for the rows it writes

**In 640x480 interlaced mode with bit 10 clear, fills, rectangles, triangles and lines write only the field that isn't being shown, and take half the time: 48 - 50% of the time with the bit set.** Of 480 rows 240 are written. When row 0 is one it should skip, the old GPU starts a fill with it all the same and then skips row 1: rows 0, 3, 5 to 479. The new one writes 1, 3, 5 to 479.
A copy writes every row and pays for every row, whatever bit 10 says (99 - 100%). An upload writes every row too; its time wasn't measured. On the old GPU only the fill was: rectangles, triangles and lines are the new GPU's.
The same halving holds for a textured triangle, 15-bit, clipped to 128x32, with cached and with fetched texels: `gpu-tex-ilace` reads 0.51 - 0.52 of the time.
Extended 2026-12-25: it was one console; textured drawing is new.
Corrected 2026-12-25: a first form of this page said that our old consoles can't confirm the first row. Their one fill shows it.
Sure: 7 units, 29 logs.
Noticed by: 480i games that draw while the picture is shown. The frame has twice the time that a full drawing would leave.
psx-spx: the dev text has the rule for all four kinds and half the time for a fill. It also says that the SCPH-1000 draws a fill's first row when it should be skipped, and skips the next. Our SCPH-1000 and the old-GPU SCPH-1001 both do that.
Evidence: gpu-fill-480i (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-copy-480i (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-tex-ilace (5501 #2 ×3).
Left out: on the old GPU (SCPH-1000, 1001) gpu-fill-480i's waits ran out after its first fill, so only that fill counts there.

## Textures, palettes and blending: what they cost

### 59. A sprite whose texels are all in the cache

**On the new GPU such a sprite costs as the flat rectangle of its size (finding 71), less 2 cycles. If no texel is drawn (all 0000h) it costs exactly 15 + H * (1 + W/2). On the old GPU a drawn one is the flat rectangle's law (finding 75) less 1, and an undrawn one is 13 + H * (1 + W/2).** The undrawn law is exact for widths 8 to 256 and heights 8, 16 and 64: the largest difference is 0 on the new GPU.

| 64 rows, W = | 8 | 32 | 128 | 256 |
|---|---|---|---|---|
| Drawn, new GPU | 404 | 1,178 | 4,262 | 8,365 |
| Not drawn, new GPU | 335 | 1,103 | 4,175 | 8,271 |
| Drawn, old GPU | 649 | 1,417 | 4,569 | 8,745 |
| Not drawn, old GPU | 333 | 1,101 | 4,173 | 8,269 |

The drawn ones 128 and 256 wide read more than the law, since a line start falls into them (finding 28).
Modulated and raw texels cost the same, and where the sprite starts doesn't matter, with one exception on the new GPU: one 8 wide that starts in the last 8 columns before X = 512 or 1024 takes half a cycle a row more, 436 against 404 cycles. That was read at 504, 508 and 1016 (`gpu-rect-x2`); 17 other places read 404. No other width was tried in those columns; 32 wide reads its normal 1,178 at 488, 500 and 512. The old GPU has no such place.
Extended 2026-12-25: it was one console; the old GPU is new. "Such a pair costs a cycle" now is a law.
Corrected 2026-12-25: a first form of this page had 1 to 2 for the old GPU, and missed X = 1016.
Sure: 7 units, 35 logs.
Noticed by: text and tile engines.
Evidence: gpu-rect-cached (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gpu-rect-x (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1); gpu-rect-x2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

### 56. An undrawn texel costs less, but by how much depends on the cache

**On the new GPU, 0000h texels save 0.02 cycles a pixel in a 64x64 sprite when the texels are cached, and 0.35 when they are not.** On the old GPU they save 0.09 and 0.27.

| 64x64, 15-bit | New GPU | Old GPU |
|---|---|---|
| Cached, drawn | 2,207 | 2,481 |
| Cached, 0000h | 2,127 | 2,125 |
| Not cached, drawn | 11,812 | 15,688 |
| Not cached, 0000h | 10,392 | 14,596 |

The difference isn't really one per pixel. When cached it is the writer's part of a row (finding 71 against finding 59). When not cached it is the wait of the fetches for the writes (finding 77).
Extended 2026-12-25: it was one console.
Sure: 7 units, 13 logs.
Noticed by: nothing alone.
psx-spx: 0.08 (old) and 0.04 (new) a pixel cached, 0.26 and 0.38 not. The old GPU's agree. The new GPU's cached one is half of it.
Evidence: gpu-transp-cached (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 77. A sprite that has to fetch its texels

**VRAM does one thing at a time. A cache line's fetch takes it for 8 cycles and stops the sprite. The write of a drawn block of up to 32 pixels takes 4 cycles and one for each 4 pixels, and a fetch that comes in between has to wait for it.** A cache line is 8 bytes: 16 texels at 4 bits, 8 at 8 bits, 4 at 15 bits. For the new GPU:

```
t   = 14 + the palette's load (finding 70)        the sprite's own clock, from the store of the last word
bus = 0                                           from when on VRAM is free
for each row:
    t += 1
    for each pair of pixels, from the left (a single last pixel counts as a pair here, but skips the line "every pair"):
        if the pair starts the row or a cache line, and the line isn't cached:
            first do every waiting write that can start before t
            if bus > t and the line before this one, in this row, was cached:  bus += 1
            t = bus = max( t, bus ) + 8
        if it is a drawn row's first pair:  t += 1
        t += 1                                       every pair
        after 32 pixels and at the row's end, if n > 0 of the block's pixels are drawn:  a write of n waits from t + 2 on
a write      : bus = max( bus, its time ) + 4 + floor(n/4)
               if the use of VRAM just before it was a write of the same row (no fetch in between), this instead:
               bus = max( max( bus, its time ) + floor((n+2)/4) - 2,  its time + 2 + floor(n/4) )
D            = the last write's end - 2;         nothing drawn: t + 1
```

So a row that draws nothing costs 1 + floor(W/2) + 8 for each line fetched. What a full row that draws costs on top of that:

| Lines fetched in the row | 4 bits | 8 bits | 15 bits |
|---|---|---|---|
| 1 | 1 (W 16) | 1 (W 8) | 2 (W 4) |
| 2 | 4 (W 32) | 4 (W 16) | 4 (W 8) |
| 4 | 8 (W 64) | 8 (W 32) | 6 (W 16) |

The old GPU is simpler. A row costs 1 + floor(W/2) + 13 for each line fetched, or 6 instead of 1 if the row's first line is cached: D = 10 + the palette's load + the rows, 1 less with a cached start. That is for a sprite that draws. One that draws nothing costs 13 + H * (1 + floor(W/2)) and 12 for each line fetched, 3 less if the first line is one of them: gpu-spr-fill reads 1,306 and 1,626 for 1306 and 1626, and 541, 861 and 797 for 541, 861 and 797.

| Test (drawings under 1,350 cycles) | Readings | Within 1 cycle | Largest miss |
|---|---|---|---|
| New GPU: gpu-spr-mix7, 2 to 256 wide, 1 to 16 rows, all depths, drawn | 632 | 98% | 5 |
| The same, nothing drawn | 508 | 100% | 0 |
| gpu-spr-w1 and -w2, every width from 1 to 72, 1 and 2 rows | 864 and 432 | 100 and 99% | 0 and 2 |
| Held out: gpu-spr-row, 16 to 320 wide, 1 to 3 rows | 348 | 100% | 0 |
| Held out: gpu-spr-mix7 with half of the rows cached | 96 | 75% | 2 |
| gpu-spr-fill and -fill2, 16 rows, a part of each row cached | 182 and 150 | 85 and 83% | 16 |
| Old GPU: gpu-spr-w1, -w2 | 288 and 144 | 100 and 100% | 0 |
| Old GPU: gpu-spr-row; gpu-spr-fill; gpu-spr-fill2 | 112, 4 and 22 | 100, 100 and 100% | 0 |

The last two tests gave the rules for a write behind a write and for a fetch behind a cached line, so they don't count as held out. Where a row has 64 cached pixels in front of its first fetch, the new GPU still takes one cycle a row more than this. Those are the misses of 16. A longer sprite also pays for each display line start in it (finding 28): gpu-spr-mix7's 256x4 at 15 bits reads 2,924 against 2,901.
Examples, cold cache and cold palette: 8x8 at 4 bits 156 cycles, 16x16 334 at 4 bits, 754 at 8 and 768 at 15.
Corrected 2026-12-25: a first form of this page had 10 cycles for each line. That is right only for rows with an even number of lines at 4 and 8 bits. A second reader found it, and also the better form of the rule for a write behind a write. A second form gave the old GPU's law for sprites that draw nothing too.
Explanation: the single port of VRAM is the usual one for such memory. The numbers 14, 2 and 4 are a fit.
Sure: 7 units, 50 logs.
Noticed by: every 2D game. Most sprite pixels in games are fetched.
psx-spx: gives 8.25 cycles for a missed line at 15 bits and 10 at 4 and 8 bits, 11 with semi-transparency. It doesn't say how it depends on where the lines fall.
Evidence: gpu-spr-mix7 (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1); gpu-spr-w1 (1001 ×2, 5501 #2 ×2, 7501 ×2, 101 ×2); gpu-spr-w2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 101 ×2); gpu-spr-row (1001 ×2, 5501 #2 ×2, 7501 ×2, 101 ×2); gpu-spr-fill (1001 ×1, 5501 #2 ×6, 7502 ×2, 101 ×6); gpu-spr-fill2 (1001 ×1, 5501 #2 ×2, 7502 ×2, 101 ×2).
Left out: the old GPU's undrawn rows of gpu-spr-fill, which have the law of their own above; drawings of 1,350 cycles or more by the law, since a display line start falls into them; the 320-wide rows of gpu-spr-fill, whose texture wraps in U; its rows A and R whose cache state the test doesn't fix.

### 78. What a cache fill costs a triangle

**In a textured triangle on the new GPU each fill adds 8.4 to 12.7 cycles to the cached time, by how many pixels lie between two fills and by the width of the triangle's rows.** At 1:1 with 15-bit texels, a fill every 4 pixels, it is 9.0 to 9.1 at any width. Triangles clipped to W x 32, opaque; cycles for each fill:

| Pixels between fills | W 48 | 64 | 96 | 128 | 160 | 208 |
|---|---|---|---|---|---|---|
| 1 | 8.4 | - | - | - | - | - |
| 2 | 8.7 | 8.7 | 8.7 | - | - | - |
| 3 | 8.9 | 8.9 | 8.9 | 8.9 | 8.9 | - |
| 4 | - | 9.0 | 9.1 | 9.1 | 9.1 | 9.1 |
| 8 | 10.8 | 10.6 | 10.5 | 10.4 | 10.3 | 10.3 |
| 16 | 11.1 | 10.4 | 9.8 | 9.5 | 9.4 | 9.2 |
| 32 | 8.5 | 12.7 | 11.4 | 10.9 | 10.6 | 9.0 |
| Old GPU, 8 | 14.7 | 14.2 | 14.0 | 13.7 | 13.6 | 13.5 |
| Old GPU, 16 | 16.1 | 15.3 | 14.5 | 14.1 | 14.0 | 13.9 |
| Old GPU, 32 | 11.1 | 17.0 | 16.1 | 15.2 | 14.8 | 12.5 |

An 8-bit texture at 8 pixels a fill (1:1) costs 9.0 to 9.1 a fill, W 128 to 208. The logs of one GPU agree to 0.2 cycles.
No law is known for triangles. Finding 77's walk is for sprites.
Sure: 3 units, 40 logs. The row for 4 pixels is one SCPH-5501, the old GPU is one SCPH-1001. These draws are longer than a display line, so line starts are in the numbers on both sides.
Noticed by: textured 3D games; at 1:1 with 15-bit textures more time goes into fills than into pixels.
Evidence: gpu-tex-fill6 (5501 #2 ×3); gpu-tex-fill7 (5501 #2 ×6, 101 ×6); gpu-tex-fill9 (5501 #2 ×6, 101 ×6); gpu-tex-fill10 (1001 ×1, 5501 #2 ×6, 101 ×6).
Left out: gpu-tex-fill9 at 1 pixel a fill has only widths up to 54; its widths below 48: 16 wide at 2 pixels a fill stays cached and 32 wide at 3 partly, and 32 and 40 wide at 2 read 8.7 like the rest.

### 39. Big textured drawings

**Texture fills dominate: a 256x256 15-bit quad takes 3.4 times as long over a full texture as over one texel.** Polled, new GPU:

| 256x256 | Drawn texels | All texels 0000h |
|---|---|---|
| 4-bit sprite | 77,026 - 77,349 | - |
| 8-bit sprite | 116,132 - 124,932 | - |
| 15-bit sprite | 190,268 - 200,115 | 171,161 - 177,746 |
| 15-bit quad | 221,789 - 230,966 | 204,143 - 212,514 |

The starts aren't tied to the frame. The fastest of four is the luckiest place, and the picture is in the numbers.
The test's 4- and 8-bit "transparent" rows aren't shown: they cost the same as the drawn ones, so the GPU may still have held the old palette.
The 15-bit quad over one texel takes 67,397 - 67,723.
Extended 2026-12-25: the cost of one fill was open; findings 77 and 78 have it.
Sure: 9 units, 74 logs.
Noticed by: every game with big textures.
Evidence: gpu-tex-opaque (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); gpu-semi-shape (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).
Left out: gpu-tex-opaque 1000 ×1, 1001 ×6 (old GPU, finding 77); gpu-semi-shape 1000 ×1, 1001 ×3 (old GPU, finding 40).

### 70. When the palette is loaded again, and what it costs

**A load of 16 entries holds bit 28 for 24 cycles on the new GPU and 20 on the old one. A load of 256 holds it for 271 and 260.** Bit 26 comes later by about the same time. The load happens:

- when the primitive names another palette address than the last load,
- when the address is the same but the last load was for 4 bits and this one needs 8 (the other way round nothing is loaded),
- after GP0(01h).

An 8-bit sprite that finds its palette's address gone because a 4-bit one with another address came between pays only for 16 entries: 1,404 cycles against 1,379 when only the page's colour depth was switched there and back, but 1,650 after an 8-bit one with another address (`gpu-clut-keep`; old GPU 1,714, 1,658 and 1,954). The texels are fetched again in all these rows; with nothing between the sprite takes 438 (489). So the upper 240 entries are kept while 4-bit palettes come and go.

The load starts with the word that names the palette, not when the command is complete. With 8 instructions between a sprite's words, bit 28 of a 4-bit sprite with a load comes at D = 20 instead of 32 (old GPU: 16 instead of 28).
In a triangle part of the load hides behind the set-up: it adds 8 cycles (old GPU) or 12 (new) for 4 bits and 248 or 259 for 8. That is against finding 11's set-up. The test's own row without a load was read in steps of 4, so against it the differences are 8 - 12 and 245 - 256.
The second rule was found with random drawings: without it 10 of 2,048 random programs draw a wrong pixel (finding 61). Shown for one console; the others draw the same pictures. That nothing is loaded the other way round is from the times here; no program of finding 61 decides it.
Sure: 8 units, 40 logs.
Noticed by: a game that switches between 4-bit and 8-bit textures over the same palette sees wrong colours without the second rule.
psx-spx: has the two parts of the palette copy, 16 and 240 entries, and a cycle for each entry.
Evidence: gpu-clut-ready (1000 ×1, 1001 ×1, 5501 #2 ×3, 7501 ×3, 7502 ×3, 101 ×1); gpu-clut-keep (1001 ×1, 7001 ×1, 7501 ×1, 101 ×1); gpu-spr28-1 (1001 ×1, 7001 ×1, 101 ×1); fuzz-gpu (1000 ×1, 1001 ×1, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-gpu 5501 ×1 (froze before its first row).

### 38. Palette loads in a row of sprites

**When the CPU sends 8x8 sprites one by one through the library, a 4-bit load hides in the CPU's own time and an 8-bit one doesn't.** The CPU needs about 201 cycles for each sprite, and the GPU stands idle for most of them. A list that keeps the GPU busy wasn't timed here. Finding 70 has what a load takes by itself. 128 sprites that change the palette each time, against 128 that don't, cycles for each sprite:

| | New GPU | Old GPU |
|---|---|---|
| 4-bit, library call, no other wait | 0.0 - 3.2 | -0.1 - 1.1 |
| 8-bit, the same | 251.4 - 253.5 | 240.3 - 240.9 |
| 4-bit, CPU waits for bit 26 each time | 16.6 - 24.3 | 8.8 - 10.6 |
| 8-bit, CPU waits each time | 252.6 - 262.8 | 256.5 - 258.6 |

The four logs of 2026-10-05 are from an earlier state of the test without the rows where the CPU waits.
Extended 2026-12-25: more units. The exact cost of one load is in finding 70. The old page's remark on fills and the palette cache is taken out: it wasn't shown.
Corrected 2026-12-25: the page called these sprites queued. The library call waits for bit 28 after each, so no two are in the FIFO at once.
Sure: 11 units, 57 logs.
Noticed by: games with one 8-bit palette for each sprite.
Evidence: clut-cost (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 40. Semi-transparent textured drawings

**On the old GPU a textured semi-transparent polygon costs 2 cycles a pixel more than an opaque one, and a sprite 1 cycle a pixel more, at any size and texel depth. On the new GPU the extra depends on the shape.** Extra cycles a pixel (bit 26, polled):

| Drawing | New GPU, median | Lowest - highest log | Old GPU |
|---|---|---|---|
| 15-bit quad 256x256 | 0.43 | 0.43 - 0.44 | 2.04 |
| 15-bit quad 16x256 | 0.69 | 0.36 - 0.71 | 2.04 |
| 4-bit quad 256x256 | 0.17 | 0.16 - 0.19 | 2.03 |
| 4-bit quad 64x256 | 0.29 | 0.12 - 0.30 | 2.04 |
| 15-bit sprite 256x256 | 0.49 | 0.46 - 0.50 | 1.03 |
| 15-bit sprite 16x256 | 0.75 | 0.74 - 1.00 | 1.02 |
| 4-bit sprite 256x256 | 0.26 | 0.26 - 0.41 | 1.02 |
| 4-bit sprite 64x256 | 0.39 | 0.39 - 0.49 | 1.02 |
| 15-bit quad 256x256 over one texel | 0.07 | 0.00 - 0.07 | 2.04 |

The new GPU's logs agree within 0.03 for every shape, but for two: one of the seven SCPH-5000 logs and the PAL SCPH-7502's. There a shape reads up to 0.35 away: the 4-bit quad 16x256 reads 0.24 and 0.35 instead of 0.07, and about as many shapes read lower as higher. The test draws over shown lines with the display on, and four starts that aren't tied to the frame are timed. So the picture is in these numbers. Without it they were not measured.
The cost is paid for the command, not for the texel: a semi command whose texels have bit 15 clear blends nothing and costs the same (finding 79).
Corrected 2026-12-25: the old page had "a flat 2 cycles per pixel" for all textured drawing on the old GPU. Sprites pay 1.
Sure: 11 units, 38 logs.
Noticed by: smoke and water in textured games on early consoles.
Evidence: gpu-semi-shape (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).
Left out: the numbers after "agree within" compare each log with the median of the new GPU's logs, shape by shape.

### 79. Which texels make a semi or mask-checked draw dear (one SCPH-5501)

**A textured draw with the semi command or with the mask check costs the same whether its texels blend or not. Both together cost no more than one. Only texels of 0000h save time, and only when they fill the first block of a row (32 pixels) or the whole row.** The last block by itself wasn't tried. 15-bit triangle, 96x32, a fill every 4 pixels:

| Texels | Opaque | Semi | Mask check |
|---|---|---|---|
| 1234h, bit 15 clear | 10,223 | 11,485 | 11,485 |
| 9234h, bit 15 set | - | 11,485 | - |
| Rows all 0000h | - | 9,454 | 9,454 |
| First block of the row 0000h | - | 10,873 | 10,873 |
| A block in the middle 0000h | - | 11,485 | 11,485 |

With both on: 11,484. If the frame buffer's mask bits stop every pixel, the time is the same: 11,484.
Explanation: the GPU reads the frame buffer back for a whole block of a row before it knows what the texels are.
Sure: one unit (SCPH-5501 #2), 6 logs.
Noticed by: nothing alone. It allows a simple rule: decide the cost by command and mask setting, not by texel.
psx-spx: says the same for every command: the cost is there whatever bit 15 of the texels is, and the mask check costs as much.
Evidence: gpu-tex-semipart (5501 #2 ×3); gpu-tex-maskpart (5501 #2 ×3).

### 93. A semi-transparent sprite that fetches its texels

**The extra for semi-transparency isn't the same when the texels have to be fetched, and it depends on where in the row the fetches fall, not on the texture's depth.** D of a sprite W x 16 on the new GPU, texels cached and not. The words are spaced. Back to back the opaque sprites take 5 cycles more by findings 59 and 77; the semi-transparent ones weren't timed that way (a flat semi rectangle takes 4 more, finding 81):

| Sprite | W 16 | 32 | 64 | 128 |
|---|---|---|---|---|
| 4-bit opaque, cached | 177 | 309 | 563 | 2,354 |
| 4-bit opaque, fetched | 305 | 610 | 1,186 | 2,353 |
| 4-bit semi, cached | 314 | 498 | 866 | 2,960 |
| 4-bit semi, fetched | 474 | 825 | 1,529 | 2,960 |
| 8-bit opaque, cached | 177 | 309 | 563 | 3,629 |
| 8-bit opaque, fetched | 478 | 926 | 1,839 | 3,629 |
| 8-bit semi, cached | 314 | 498 | 866 | 4,459 |
| 8-bit semi, fetched | 605 | 1,166 | 2,277 | 4,459 |

A 128 wide sprite doesn't fit the cache, so "cached" isn't there.
A 4-bit sprite 16 wide that starts at U = 8 fetches at its pixels 0 and 8, like an 8-bit one, and takes the same time as that one: 605 and 605. The place on the screen (X 32, 22, 24) changes nothing. Over the 16 rows the fetches cost the semi 4-bit sprite at W = 16 160 cycles and the opaque one 128, but the semi 8-bit one 291 and the opaque one 301.
No law is known (see Open). Finding 77 has the opaque sprites'.
Sure: 3 units, 6 logs. All three consoles read the same, but for two of the 128 wide cells, where the 101 is 1 less and 4 more.
Noticed by: smoke, shadows and lights in 2D games.
psx-spx: 11 cycles for a missed line at 4 and 8 bits with semi-transparency, 10 without. It has nothing on the place in the row.
Evidence: gpu-semi-fill (7001 ×1, 7501 ×1, 101 ×1); gpu-semi-fill2 (7001 ×1, 7501 ×1, 101 ×1).

### 92. What makes the GPU forget its cached texels

**The texture cache is emptied by GP0(E1h) with another page address or a change between 4 bits and more, even if the old value is set again before the next drawing, by a polygon with another page word, by GP0(80h), GP0(A0h), GP0(C0h) and by GP0(01h). A fill doesn't empty it, nor does a change from 8 to 15 bits.** An 8-bit 48x16 sprite is drawn, one thing is done, and the sprite is timed again:

| Between | New GPU | Old GPU |
|---|---|---|
| nothing | 438 | 489 |
| GP0(E1h) with the same value | 438 | 489 |
| GP0(E1h) to 15 bits and back | 438 | 489 |
| a fill | 438 | 489 |
| a sprite over the same cache lines from other rows | 1,379 | 1,658 |
| GP0(E1h) to another page and back | 1,379 | 1,658 |
| GP0(E1h) to 4 bits and back | 1,379 | 1,658 |
| a 4-bit sprite of another page | 1,379 | 1,658 |
| an 8-bit sprite of another page | 1,379 | 1,658 |
| a polygon with another page word | 1,379 | 1,658 |
| a copy of 1x1 | 1,379 | 1,658 |
| an upload of 1x1 | 1,379 | 1,658 |
| a download of 1x1 | 1,379 | 1,658 |
| GP0(01h) | 1,650 | 1,954 |

The lowest number is a sprite whose texels are all cached. GP0(01h) also costs the palette's load (finding 70). `gpu-tex-flush2` tried 12 other values of GP0(E1h) there and back, all from an 8-bit page. Page X, page Y and 4 bits against 8 empty the cache; the dither bit, bit 10 and 8 against 15 bits don't. No value changed the blend mode alone. `gpu-tex-flush3` sent the same words by DMA2 and by the CPU, with the same result.
The fill wrote 16x1 pixels somewhere else. What happens when a fill changes the texels themselves wasn't tested here.
Sure: 5 units, 22 logs. The table of gpu-tex-flush2 is from three new-GPU consoles.
Noticed by: every game that changes its texture page often. An emulator that keeps the lines over a page change draws too fast. One that keeps them over an upload draws old texels.
psx-spx: has the same list. This is the check, with times, on both GPUs.
Evidence: gpu-tex-flush (1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×2, 101 ×2); gpu-tex-flush2 (7001 ×2, 7501 ×2, 101 ×2); gpu-tex-flush3 (7001 ×2, 7501 ×2, 101 ×2).

## Drawing while the picture is shown

### 26. The old GPU's drawing ignores the picture, the new GPU's does not

**On the old GPU a 256x256 drawing takes the same time in every display mode. On the new GPU the time changes with the mode, and it isn't simply "more picture, more time".** Polled and counted from the command's first word (about 40 cycles more than D), drawn at (0,256), with the display at (0,0). So in the 240-line modes the drawing isn't on the screen itself. Each test run draws four times; the cells give the fastest and the slowest, medians over the logs:

| New GPU | GP1(03h) = off | 320x240, 15-bit | 640x480i, 15-bit | 640x480i, 24-bit |
|---|---|---|---|---|
| Flat rectangle | 33,890 - 35,703 | 35,243 - 35,295 | 34,347 - 36,012 | 37,187 - 37,196 |
| Semi rectangle | 54,494 - 54,583 | 50,655 - 53,477 | 55,577 - 55,626 | 53,818 - 59,238 |
| Fill | 6,069 - 6,116 | 5,933 - 6,023 | 5,566 - 6,199 | 6,648 - 6,695 |
| Copy | 88,255 - 88,324 | 84,459 - 84,996 | 84,911 - 85,003 | 87,551 - 92,046 |
| 15-bit sprite, texels drawn | 198,393 - 202,553 | 196,046 - 199,344 | 201,062 - 205,939 | 209,190 - 217,275 |
| 15-bit sprite, texels all 0000h | 175,488 - 179,736 | 173,364 - 176,577 | 177,930 - 182,856 | 184,614 - 192,750 |

| Old GPU | GP1(03h) = off | 320x240, 15-bit | 640x480i, 15-bit | 640x480i, 24-bit |
|---|---|---|---|---|
| Flat rectangle | 35,067 - 35,094 | 35,062 - 35,116 | 35,064 - 35,110 | 35,065 - 35,118 |
| Semi rectangle | 101,879 - 101,926 | 101,883 - 101,932 | 101,880 - 101,931 | 101,881 - 101,932 |
| Copy | 106,593 - 106,643 | 106,593 - 106,643 | 106,593 - 106,642 | 106,590 - 106,643 |

The first column is not a time without the picture. The new GPU goes on fetching when GP1(03h) switches the display off (finding 91), and this test doesn't set a mode first.
The sprite reads its texels from VRAM as the last program left it. In some runs they were all zero, so nothing was drawn. That is why it has two rows.
The PAL SCPH-7502's one run reads other numbers for some cells, for example 35,561 (flat) and 49,613 (semi) in the first column. Its frames are PAL frames.
Extended 2026-12-25: more units, and fastest and slowest instead of the fastest alone.
Sure: 11 units, 41 logs.
Noticed by: a new-GPU emulator that charges a fixed tax for the picture will be wrong in one mode or another. In the table a fill takes from 5,566 to 6,695 cycles, a fifth more, and a semi-transparent rectangle from 50,655 to 59,238, a sixth more.
psx-spx: the dev text agrees: the old GPU has one speed in every mode, and 640x480i in 24 bits costs the new one 5 to 10% more.
Evidence: gpu-scanout (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 27. What the picture costs a long polygon

**On the new GPU a polygon with legs of 128 takes 1 to 10% longer in the picture than in the blanking, by kind. On the old GPU it takes at most 0.3% longer.** Mean over 16 starts, 512x240, 15-bit, lowest and highest log. The blanking is timed from one start:

| Polygon | New GPU, blanking | Extra in the picture, % | Old GPU, blanking | Extra, % |
|---|---|---|---|---|
| Flat | 4,415 | 6.1 - 6.3 | 4,976 | 0.2 - 0.3 |
| Gouraud | 8,685 | 1.0 - 1.2 | 9,350 | 0.1 |
| Semi flat | 6,709 | 9.7 - 9.8 | 13,462 | 0.1 |
| Semi gouraud | 8,745 | 6.6 - 6.7 | 26,192 | 0.0 |
| 15-bit textured 1:1 | 27,500 | 7.7 - 7.9 | 36,410 | 0.0 |
| 4-bit textured 1:1 | 12,805 | 5.2 - 5.5 | 14,894 | 0.0 - 0.1 |
| Gouraud and textured | 27,616 | 7.7 - 7.9 | 36,532 | 0.0 |
| 15-bit minified | 19,598 | 8.5 - 8.6 | 29,410 | -0.1 - 0.0 |
| Flat 256x64 | 4,345 | 6.1 - 6.3 | 4,658 | 0.1 |
| Gouraud 256x64 | 8,621 | 0.9 - 1.1 | 9,031 | 0.1 |

Extended 2026-12-25: more units.
Sure: 10 units, 37 logs.
Noticed by: frame times of heavy scenes.
Evidence: gpu-shape-time17 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×6, 101 ×1).

### 28. Both GPUs pause a drawing at the start of a display line

**A drawing during which a new display line starts takes longer, in the vertical blanking too: about 41 cycles on the old GPU, about 22 to 25 on the new. On the new GPU wide rows of flat, gouraud and textured drawings hide most or all of it. Fills and semi-transparent rectangles pay it whole at any width measured (22 to 29).** Slowest minus fastest of eight start points an eighth of a line apart, drawings of 270 to 2,152 cycles:

| Kind | New GPU, median | Range | Old GPU, median | Range |
|---|---|---|---|---|
| Flat rectangles and triangles | 10 | 0 - 27 | 41 | 10 - 45 |
| Gouraud and textured | 3 | 0 - 26 | 41 | 3 - 42 |
| Semi-transparent | 25 | 0 - 25 | 41 | 0 - 42 |
| Fills | 22 | 22 | 42 | 39 - 42 |
| Lines | 0 | 0 - 23 | 39 | 1 - 41 |

`gpu-shape-time57` and `-time59` start one drawing at 32 places along a line and show where the pause is hidden. In the blanking, new GPU, the median delay of the starts that are held up, and how many of the 32 are:

| Drawing | Narrow | Wide |
|---|---|---|
| Flat triangle strip | 4 pixels: 22 at 7 starts | 48: 8 at 20 starts |
| Flat rectangle | 4: 22 at 4 starts | 32: 10 at 13 starts |
| Gouraud strip | 4: 23 at 6 starts | 48: 7 at 1 starts |
| Semi rectangle, 16 rows | - | 128: 25 at 24 starts |
| Fill, 16 rows | - | 256: 27 at 5 starts |

A few starts of a wide flat shape are still held up by the full 22: those whose first or last rows meet the pause. A drawing of under 270 cycles often lets no line start fall into it: from 150 to 270 cycles the median is 0 (new) and 1 (old), nine tenths are within 22 and 39, and the largest are 26 and 45. Under 150 nine tenths are within 0 and 3.
Explanation: VRAM is refreshed there. What the new GPU's writer still has waiting is written after the pause without holding up the rows.
Corrected 2026-12-25: the old page had one median for the new GPU, 15 to 25 cycles. It depends on the kind and the width. A first form of this page let wide rows hide the pause for every kind.
Sure: 10 units, 376 logs.
Noticed by: nothing alone. It is about 1% of a drawing on the new GPU and 2% on the old.
psx-spx: nocash's text gives the refresh 2% on average on the old GPU and very little on the new, which agrees.
Evidence: gpu-shape-time, 3, 4, 5, 6, 11, 18, 21, 24, 60, 61, 62 (1000 ×12, 1001 ×24, 5000 ×65, 5501 ×57, 5501 #2 ×36, 7001 ×57, 7501 ×48, 7502 ×12, 9001 ×21, 101 ×12); gpu-shape-time57 (5000 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); gpu-shape-time59 (5000 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).
Left out: of these tests 5501 ×1 (the slow state of finding 73); gpu-shape-time57 1000 ×1, 1001 ×2 (the table is for the new GPU; the old one's 41 cycles are in the table above it); gpu-shape-time59 1000 ×1, 1001 ×2 (the same); of gpu-shape-time57 and 59 only the rows shown; the others agree.

### 29. In the picture the new GPU also fetches the line, which holds a drawing for longer

**On the new GPU a drawing that runs into the start of a shown line is held by 74 to 103 cycles, a large flat one by up to 120 and a copy of a single row by about 50. At 320 wide there are two smaller holds in the middle of the line.** The old GPU has only the pause of finding 28. Largest delay over 300 start points 2 cycles apart:

| Drawing | New GPU, 320x240 | 512x240 | Old GPU, 320x240 |
|---|---|---|---|
| Line 1x64 | 94 | 94 | 38 |
| Semi rectangle 16x16 | 99 | 99 | 42 |
| Fill 16x16 | 93 | 93 | 42 |
| Copy 16x1 | 49 - 50 | 48 - 50 | 42 |

Over 90 start points across a whole line (`gpu-rect-mix1`, 320x240):

| Drawing | Fastest | Slowest, more than that | Start points over 10 cycles slower than the fastest |
|---|---|---|---|
| Fill 64x4 | 52 | 88 - 89 | 10 |
| Flat 64x1 | 59 | 74 - 75 | 7 - 8 |
| Flat 64x4 | 161 | 92 - 93 | 21 |
| Flat 16x16 | 183 | 83 | 21 |
| Semi 64x4 | 236 | 102 | 33 |
| Fill 320x16 | 416 | 101 | 55 |
| Flat quad 64x16 | 654 | 108 | 68 - 69 |
| Flat 320x4 | 673 | 109 - 110 | 76 |
| Flat triangle 64x64 | 1,219 | 120 | 71 |

At 320 wide a line has three holds: the largest at its start, and two of 31 to 39 cycles in the middle, 27 start points or 648 cycles apart. The flat 64x4 is held from 21 places, and only 9 of them are the line's start; the fill of 64x4 from 10 and 5. All four consoles agree.
So a drawing of up to about 200 cycles mostly runs undisturbed: only 7 to 21 of the 90 places are held at all. A drawing of several hundred cycles meets something from most places. The width of the display mode doesn't change the largest delay.
Explanation: the display circuit reads the line's pixels from VRAM in bursts, and most of them at the line's start.
Extended 2026-12-25: more units, and the second table. Its triangle was measured from another base than the other rows at first; now every row counts from its fastest start.
Corrected 2026-12-25: a first form of this page took every held place for the line's start and missed the two smaller holds.
Sure: 10 units, 19 logs.
Noticed by: see finding 26.
Evidence: gpu-shape-time74 (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×1, 101 ×1); gpu-rect-mix1 (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1).

### 86. A long fill in the picture, by display width

**A 256x256 fill takes 5,446 cycles in the blanking. In the picture it takes 5 to 14% more, and the more the wider the display mode.** Fills into shown lines, fastest quarter and slowest of 90 start points across a line, 15-bit:

| Display width | 256x64 | Slowest | 256x256 | Slowest |
|---|---|---|---|---|
| 256 | 1,401 | 1,504 | 5,719 | 5,823 |
| 320 | 1,441 | 1,545 | 5,840 | 5,944 |
| 512 | 1,481 | 1,584 | 5,981 | 6,065 |
| 640 | 1,522 | 1,624 | 6,135 | 6,184 |

A short fill that contains a line start pays about 100 cycles more than one that doesn't (finding 29).
Sure: 5 units, 5 logs. One run on each of five consoles, new GPU only.
Noticed by: games that clear the screen while it is shown.
Evidence: gpu-fill-width1 (5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1).

### 30. Copies in the picture

**On the new GPU a copy 16 pixels wide takes about 7% longer in the picture than in the blanking. A wide one takes 1% longer at 320x240 and 5% at 512x240.** 32 rows, percent:

| Width | New GPU, 320x240 | 512x240 | Old GPU, 320x240 | 512x240 |
|---|---|---|---|---|
| 16 | 7.0 | 7.3 | 3.8 | 4.0 |
| 32 | 2.4 | 4.6 | -0.2 | -0.2 |
| 64 | 4.4 | 6.2 | 1.3 | 1.3 |
| 128 | 1.8 | 5.2 | 0.6 | 0.7 |
| 256 | 0.9 | 5.5 | 0.3 | 0.3 |
| 512 | 0.6 | 5.1 | 0.2 | 0.2 |

These are medians over the logs. Narrow copies have two values, not a spread, and one console can read either in different runs: at 32 wide too, at 64 wide in 320x240 near 3.1% or near 4.5%, at 16 wide in 512x240 near 7% or near 10.5%. Explanation: the test draws four times and prints the fastest. So short a copy meets one line start more or less by where it begins, and a run reads the lower value if one of its four starts meets one less. From 128 pixels on the logs agree to 2 points.
The PAL SCPH-7502 reads 3.8% at 16 wide in 320x240, and it differs at other widths too.
Extended 2026-12-25: more units and all widths.
Sure: 10 units, 37 logs.
Noticed by: scrolling by copies.
Evidence: gpu-copy3 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×6, 101 ×1).
Left out: gpu-copy3 5501 ×1 (the slow state of finding 73).

### 31. Short timings in the picture differ from run to run, unless the start is tied to the line

**A 64x64 copy in the picture takes up to dozens of cycles more or less from run to run when the test finds the VBlank by polling I_STAT and then waits in a loop. When the start is tied to Timer 0, which restarts at each line, the runs agree within about 1 cycle on average.** 320x240, the drawing's time at 32 start places; mean over the places of (largest - smallest over the runs):

| Drawing | 7501, as found (6 runs) | 7501, VRAM filled first (4 runs) | 7501, filled first, 3 shapes only (12 runs) | 5501 #2, as found (3 runs) | 5501 #2, filled (3 runs) | 5501 #2, filled, 3 shapes (3 runs) |
|---|---|---|---|---|---|---|
| Copy 64x64 | 33.7 | 3.0 | 5.9 | 25.5 | 21.6 | 19.4 |
| Copy 256x32 | 38.7 | 20.4 | 14.6 | 33.3 | 29.9 | 32.0 |
| 4-bit sprite 256x16 | 11.6 | 2.7 | 1.1 | 7.8 | 7.5 | 8.1 |

The tests that lock the start to Timer 0:

| Test | Runs | Mean spread |
|---|---|---|
| gpu-shape-time74, semi rectangle 16x16, 300 places | the 7501's 4 | 0.16 |
| The same, copy 16x1 | the 7501's 4 | 0.28 |
| gpu-rect-mix1, flat 64x4, 90 places | 4 consoles | 0.10 |
| The same, flat 320x16 | 4 consoles | 1.38 |
| gpu-shape-time70, copy 64x64, 540 places | the 7501's 4 | 0.87 |
| The same | the 5501 #2's 3 | 0.47 |
| The same, copy 256x32 | the 7501's | 0.87 |
| The same | the 5501 #2's | 1.08 |

So the cause is where in the line the drawing starts: each polling loop ends a few cycles sooner or later. The same two copies that differ by dozens of cycles with a free start agree over runs from two sessions when it is locked. A few cycles are enough, because the time is a sawtooth over the start: it falls by 4 for a start 4 cycles later and then jumps up by as much as 160. A place that lies on such a jump can differ even with a locked start: 4 or 5 of the 540 places do so for the 256x32 copy, by up to 124. At 512x240 that copy has more of them, and its mean spread is 6.7 and 8.0.
The 7501's runs agree better where VRAM was filled first, the 5501's don't. All the 7501's filled runs were made on one day, so that says little about VRAM.
Corrected 2026-12-25: earlier forms of this page took the start places for fixed and looked for the cause in VRAM. They also called the third column "cleared", but it is the same fill as the second. A later form said that the big copies weren't timed with a locked start.
Sure: 5 units, 46 logs.
Noticed by: anyone who compares an emulator with one console run in the picture. In a test with a free start, one place can be off by over 100 cycles without an error. With a locked start a few cycles are one, unless the place lies on a jump.
Evidence: gpu-shape-time68 (5501 #2 ×3, 7501 ×6); gpu-shape-time68c (5501 #2 ×3, 7501 ×4); gpu-shape-time68e (5501 #2 ×3, 7501 ×12); gpu-shape-time70 (5501 #2 ×3, 7501 ×4); gpu-shape-time74 (7501 ×4); gpu-rect-mix1 (5501 #2 ×1, 7001 ×1, 9001 ×1, 101 ×1).
Left out: gpu-shape-time70 1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1 (one run a console, and the finding is about runs of one console); gpu-shape-time68 1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1 (one run a console, and the finding is about runs of one console); gpu-shape-time68c 1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1 (the same); gpu-shape-time68e 1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1 (the same); gpu-shape-time74 1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1 (the same, but for the 5501 #2's three runs, which agree as well).

### 91. Switching the display off doesn't stop the new GPU from fetching the picture

**With GP1(03h) = 1 a drawing on the new GPU is held up as with the picture shown in the same mode.** `gpu-cut-fill2` cuts a 256x128 fill at 81 moments and counts what is drawn by then. It does so with the display off (the mode set to 320 wide) and on at four widths (512 isn't in the table). How far the display-off counts are from the others, blocks of 16 pixels, mean over the moments:

| Compared with | New GPU | Old GPU |
|---|---|---|
| Display on, 320 wide | 1.2 | 0.5 |
| Display on, 256 wide | 15.2 | 0.6 |
| Display on, 640 wide | 28.8 | 0.6 |

Whole drawings say the same: a 256x256 fill takes 6,069 cycles with the display off (polled, finding 26), but 5,446 in the vertical blanking.

**An empty vertical range, GP1(07h) with Y1 = Y2, doesn't stop it either.** `gpu-tex-noscan` times 19 rectangles, sprites and quads from the 53rd line after the VBlank's start, with an empty range and with the display on. New GPU, polled from the first word, cycles for 256x256:

| Drawing | Range empty | 320x240 | 512x240 |
|---|---|---|---|
| Flat rectangle | 35,290 | 35,246 | 35,657 |
| 15-bit sprite | 199,326 | 199,327 | 202,623 |
| 15-bit quad | 230,936 | 230,789 | 234,387 |

Over all 19 the empty range is 0.0% off the 320x240 times on average and 0.8% at most.

So a timing test with the display off or an empty range still measures the picture. To draw without it, wait for the vertical blanking.
Sure: 12 units, 60 logs. `gpu-cut-fill2` is one run a unit, and only its 320-wide mode was tried with the display off. On the old GPU the picture costs nothing either way (finding 26).
Noticed by: a program that switches the display off to draw faster. On the new GPU it gains nothing.
psx-spx: says the same of GP1(03h), and advises to lengthen the vertical blanking with GP1(07h) instead. The first half is checked here. Of the second only this much: a range with nothing in it doesn't work. The dev text measured a range of one line, and a large flat quad was drawn about 5% faster.
Extended 2026-12-25: the empty range.
Evidence: gpu-cut-fill2 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); gpu-tex-noscan (5501 #2 ×3, 7501 ×3, 7502 ×3, 101 ×1); gpu-scanout (5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); gpu-fill-width1 (5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1).
Left out: gpu-tex-noscan 1000 ×1, 1001 ×1 (old GPU, the same times in all three cases); gpu-scanout 1000 ×1, 1001 ×3 (old GPU; finding 26 has its table).

## GP1(01h) while something is being drawn

### 16. GP1(01h) stops a drawing part-way

**The reset ends the running drawing. What is written stays, the rest is never drawn.** Pixels kept when the reset comes N cycles after the last word, 256x256 area:

| Drawing | N | New GPU | Old GPU |
|---|---|---|---|
| Fill (65,536 pixels) | 1,024 | 11,136 - 12,864 | 11,424 |
| | 4,096 | 45,808 - 49,760 | 44,800 |
| Flat rectangle (65,536) | 4,096 | 7,612 - 7,770 | 7,674 - 7,682 |
| | 16,384 | 30,526 - 32,186 | 30,692 - 30,758 |
| Flat triangle (32,640) | 4,096 | 7,578 - 7,999 | 7,622 - 7,642 |
| Gouraud triangle (32,640) | 4,096 | 3,854 - 3,890 | 3,755 - 3,765 |

GPUSTAT read right after the reset (bits 26, 27, 28 in this order):

| | New GPU | Old GPU |
|---|---|---|
| A drawing was cut | bit 26 clear, bit 28 set in 1,656 of 1,656 | both set in 252 of 252 |
| It had finished | both set in 736 of 736 | both set in 112 of 112 |

On the new GPU bit 26 comes back 16 to 128 cycles after the reset (steps of 8; 16 is also what the test reads when the bit was never clear). So wait for bit 26 after GP1(01h), not for bit 28 alone.
If the reset comes during the set-up, no pixel is drawn at all, and bit 26 is set in the first read. The 212 resets of that kind (up to 128 cycles after a triangle's last word) aren't in the table.
Extended 2026-12-25: more units.
Sure: 11 units, 53 logs.
Noticed by: a game that resets the command buffer to drop a list which is still being drawn.
Evidence: gpu-abort (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 84. What a reset keeps of a drawing that has just begun

**In its first 260 cycles a cut fill keeps on the old GPU exactly the 16-pixel blocks that finding 75's law has written by then. The new GPU keeps more at first and later fewer.** With t = the time from just before the store of the last word to just after the store of the reset:

```
old GPU:  row r's block k is kept if   r * (7 + W/16) + k  <  t - 18
```

`gpu-cut-fill1` (16, 64 and 256 wide, blanking, t up to 260): the old GPU fits in 383 of 384 readings and is one block off in the other. With 5 instead of 7 the new GPU keeps 0 to 10 blocks more at 16 wide, 0 to 20 at 64 and 0 to 27 at 256.
`gpu-cut-fill2` goes on to 4,800 cycles with a 256x128 fill in the shown lines. Blocks kept less the law's (of 2,048), over all display widths:

| t | New GPU, NTSC | New GPU, PAL | Old GPU |
|---|---|---|---|
| under 260 | -7 to 27 | -51 to 23 | 0 |
| to 700 | -38 to 27 | -56 to 27 | 0 |
| to 1,000 | -87 to 24 | -69 to 24 | -32 to -22 |
| to 2,500 | -209 to -4 | -256 to -1 | -32 to 0 |

The old GPU falls back by about two rows when a line starts (finding 28). The new GPU falls back as the picture's fetches take their time from it, the wider the display the more. At 640 wide and 24 bits the difference goes down to -330 blocks (gpu-cut-fill3).
Why the new GPU is ahead at first isn't known.

Small drawings: number of `nop` instructions between the last word and the reset at which the first pixels are kept (steps of 4):

| Drawing | New GPU | Old GPU |
|---|---|---|
| Flat rectangle 64x22 | 12 | 12 |
| Flat line, steep | 20 | 20 |
| Flat triangle | 36 | 40 |
| Gouraud triangle | 180 | 184 |

So a drawing that is cut during its set-up leaves nothing. After that a flat rectangle keeps about 2 pixels more for each cycle. At some moments, about once a row, both GPUs keep fewer pixels than a moment before: for the rectangle 220 at 124 `nop`s and 126 at 128 on the SCPH-7001, 272 at 168 and 210 at 172 on the old GPU. Other consoles drop at other moments. Why isn't known.
Corrected 2026-12-25: a first form of this page gave the law without its limit of 260 cycles, and an explanation that the later moments don't bear out. A second form saw the drops on the new GPU only.
Sure: 9 units, 27 logs. One run each.
Noticed by: nothing known in games.
Evidence: gpu-cut-fill1 (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); gpu-cut-fill2 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); gpu-cut-fill3 (5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); gpu-cut-start1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1).
Left out: gpu-cut-fill2 from 2,500 cycles on, where the fill is done or nearly.

## Pixels between VRAM and RAM

Findings 10, 12, 13 and 14 have a transfer's start. This part is about its blocks.

### 90. An upload by DMA2 in blocks of 32 or 64 words loses data at some moments, in blocks of 8 or 16 never

**The GPU's command buffer holds 16 words, and DMA2 doesn't look at it inside a block (finding 49). If the GPU stops taking words for a moment inside a larger block, words are lost.** An upload of 64x4 pixels was started at every fourth line of the frame and at 64 places along the line. Percent of the starts that lost data:

| Display | Block | New GPU | Old GPU |
|---|---|---|---|
| Any of four | 8 or 16 words | 0 | 0 |
| 320x240 | 32 | 2.9 - 3.6 | 4.8 - 5.4 |
| 320x240 | 64 | 4.3 - 7.3 | 6.5 - 6.8 |
| 640x480i | 32 | 3.0 - 4.8 | 5.1 - 5.9 |
| 640x480i | 64 | 6.2 - 10.4 | 7.0 - 7.3 |
| Off | 32 | 2.9 - 3.9 | 4.8 - 5.3 |
| Off | 64 | 4.4 - 7.2 | 6.5 - 6.9 |

It happens with the display off too: the new GPU's fetches go on then (finding 91). Where in the line the losing uploads start (320x240): with 32-word blocks 90% within the first 102 cycles on the new GPU (83 - 98 by log) and 60% on the old, where most of the others start in the 34 cycles after that. So the pause at a line's start (finding 28) is what does it. With 64-word blocks only 44% of the new GPU's do. Another quarter starts in the 68 cycles after that, and the rest about 1,050 or about 1,700 cycles into the line.

What a loss looks like:

| | New GPU | Old GPU |
|---|---|---|
| 32 words, exactly 28 halfwords wrong | 95% of the losses | 46% |
| 32 words, the GPU still waits for words at the end | 0% | 3% |
| 64 words, the GPU still waits | 9% | 68% |

So as a rule the number of words is right and the picture is wrong: later words of the block stand where the lost ones belong. In the third row's share the GPU is short of 32 words, always. It then takes the next commands as pixels.
Explanation: 28 halfwords are 14 words, and that is a block of 32 less the 18 that fit while the GPU takes nothing (findings 17 and 49). The count of waiting words goes round at 32. So overwritten words still count, but a whole round of 32 is forgotten.
Corrected 2026-12-25: a first form of this page said that the lost words are always missing at the end.
Sure: 6 units, 60 logs. The PAL SCPH-7502 is at the low end of the new GPU's 64-word numbers. The old GPU is one SCPH-1001.
Noticed by: a program with 32-word blocks loses an upload now and then on a console and never on an emulator that has no such loss. Sony's library uses 16.
Evidence: gpu-dma-map (1001 ×10, 5501 #2 ×10, 7001 ×10, 7501 ×10, 7502 ×10, 101 ×10).
Left out: the test's first part, which runs in whatever display mode the program before it left. A part has 4,096 starts, 4,928 on the PAL console; some parts stopped earlier, and the percentages are of the starts that were measured.

### 89. A download by DMA2 in blocks over 16 words overruns the GPU's 64-word read buffer

**The GPU reads VRAM into a buffer of 64 words. DMA2 takes a block's words without asking whether they are there. When it passes the GPU it gets the words of 64 places before, and the GPU counts them wrong.** With a full buffer (one block, 3,000 cycles after the command):

- a block of up to 64 words is right: 0 wrong words in 20 blocks,
- a longer block gets 66 to 75 right words, then old ones,
- the GPU's own count then stands as if ((B - 1) mod 64) + 1 words had been taken, not B: 44 of 44 blocks of 16 to 256 words.

A whole 128x64 download (4,096 words), directly after bit 27 is set:

| Block | Wrong words | Words still in the GPU at the end | An upload after it |
|---|---|---|---|
| 16 words | 0 | 0 | works |
| 32, 64, 128 | 4,001 - 4,029; in gpu-dmabs4 3,970 - 4,032 | 2,560 - 3,712; 2,560 - 3,776 | does not finish within 400,000 cycles (12 of 12), unless GPUREAD is emptied first or GP1(01h) is sent (then it hung 0 and 0 times of 12) |

Both GPUs do this.
Sure: 2 units, 6 logs, two runs' worth of lines each. The buffer's size is certain: the stale words are exactly 64 back (`gpu-dmabs4` prints them).
Noticed by: a program that reads the screen back in 32-word blocks gets a picture with repeated parts, and its next upload hangs.
psx-spx: recommends blocks of 16 words; it doesn't say what happens with more.
Evidence: gpu-dmabs3 (1001 ×1, 7001 ×1); gpu-dmabs4 (1001 ×1, 7001 ×1); gpu-dmabs5 (1001 ×1, 7001 ×1).

### 19. How long a transfer takes by block size

**An upload of 4,096 words costs the new GPU about 4,390 cycles, start included, and 11.2 for each block.** In 64-word blocks it is about 170 less than that. **A download in 16-word blocks takes 1.2 times as long as an upload in such blocks on the new GPU and 1.7 times on the old.** 4,096 words in the vertical blanking:

| Transfer | New GPU | Old GPU |
|---|---|---|
| Upload, 8-word blocks | 10,120 - 10,129 | 10,293 - 10,329 |
| 16 | 7,244 - 7,262 | 7,380 - 7,465 |
| 32 | 5,818 - 5,822 | 5,967 - 6,038 |
| 64 | 4,927 - 5,175 | 5,092 - 5,240 |
| Download, 16-word blocks, 512x16 | 8,830 - 8,888 | 12,373 - 12,376 |
| The same, 64x128 | 8,829 - 8,887 | 13,016 - 13,029 |

The test doesn't read its uploads back. By finding 90 an upload in 32- or 64-word blocks can lose words.
On the old GPU a download takes longer when it has more rows. On the new one the shape doesn't matter.
Corrected 2026-12-25: the old page had 12 to 14 cycles for a block. It also gave times for downloads in 128-word blocks. Finding 89 shows that such a download returns wrong words, so its time means nothing.
Sure: 10 units, 33 logs.
Noticed by: games that stream pictures.
Evidence: gpu-dmabs2 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

## Open

- **What a cache fill costs a triangle, as a law** (finding 78). A fixed cost for each fill is ruled out: it is 8.4 to 12.7 by spacing and width. Finding 77's walk for sprites hasn't been carried over. Triangles of one to three rows, 8 to 64 wide, in the blanking, would show the first fills one by one.
- **A sprite's fetch behind 64 cached pixels** (finding 77) costs a cycle a row more than the walk says. A rule for the first fetch of a row is ruled out: rows that start with a fetch fit exactly, and so do those with 32 cached pixels in front.
- **What a fetch costs a semi-transparent sprite** (finding 93). Ruled out: a fixed cost for each fetch or for each row, the place on the screen, the texture's depth, and one more use of VRAM of a fixed length for the read-back of each 16 pixels. The sprite's rows one by one, 1 to 4 of them, with one and with two fetches in 16 pixels, would show more than 16 rows at once.
- **Slivers on the new GPU.** Finding 74 misses triangles 2 to 6 wide and 64 or more tall by up to 22 cycles. It isn't the set-up, which is exact (finding 11). Triangles 1 to 8 wide and 64 tall with the slope on the left, all eight widths, would show the rule.
- **Copies that overlap themselves to the right.** Finding 32's blocks of 128 pixels suggest that pixels repeat only from block to block. A copy of 300x1 from X = 0 to X = 1 over a row of counting pixels, read back, would settle it. The random programs don't: see finding 61.
- **Copies from 33 to 47 pixels a row.** Finding 32's two formulas meet somewhere there. Repeat `gpu-wh` with these widths.
- **What a narrow quad takes on the new GPU** (finding 25). A quad is done at the later of two times, but the 16x64 is done 24 cycles sooner. Flat quads 1 to 32 wide and 64 tall with both halves alone would show where it changes.
- **A triangle far to the right that pays no rows** (finding 53). It starts at X = 900 and ends at 1028, past the end of VRAM. Whether the place or the far edge decides isn't known. The same triangle at X = 600, 800, 890 and 900 would tell.
- **A semi-transparent rectangle cut on the left** pays about a cycle a row more than one cut on the right to the same 11 columns (finding 60).
- **When the old GPU loses a word behind an upload** (finding 82). It isn't the gap alone: it loses in some runs at 2 to 4 `nop`s too.
- **Why a cut fill on the new GPU is ahead of the law at first, and why a cut rectangle sometimes keeps fewer pixels than one cut earlier** (finding 84). Writes that are still done after the reset would explain more blocks, but not a cut that keeps fewer than the one before it.
- **The polygon size limit** of 1,024 by 512 (finding 62), and colour depth 3 (finding 65). Both are psx-spx's. No public test here reaches them.
- **The exact timing with a drawing area or a texture window that cuts rows on a slope.** Findings 53, 54 and 60 cover whole shapes and one edge.


## Moved to other chapters

These findings of the first edition were worked out anew there:

- **[Screen timing](time.md):** findings 3 to 9 and 48, under the same numbers (line and frame lengths, PAL, 480i, Timer 0's dots, GPUSTAT bit 31, GP1(00h) and the frame).
- **[The MDEC](dma.md):** findings 41 to 47, now M41 to M47.

Finding 19 stays here for the GPU's side. What DMA2 does on the CPU's bus belongs to [the DMA chapter](dma.md).

### Tests this page does not use

448 GPU tests have a public log. The source of 444 is public too, 22 of them only since 2026-12-25. For 4 there is no source, and they aren't cited. Many of the first kind aren't cited either: they measure DMA2 on the bus, uploads polled by the CPU, or the line and frame, or they are steps on the way to a test that is cited.

## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice.


### A1. PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/core/gpu.cc` and `src/gpu/soft`.** Its pairs of texels in rectangles, its palette copy with the reload by address and depth, the wrap of fills at X = 1024 and the answers of GP1(10h) on the new GPU follow the consoles as described here. It counts drawing time only when its draw timing setting is on, which is off by default. A copy's time is always counted. What differs:

| Where | What it does | Consoles |
|---|---|---|
| `GPU::readStatus`, bit 25 | with GP1(04h) = 1 the bit is always set, because the FIFO never fills | findings 17 and 50: it falls at 9 words, and words past 16 are lost |
| `FastFill::processWrite` | a fill costs 10 + 5 a row + 0.08 a pixel: 657 cycles for 64x64 | finding 73: 592; 256 wide it is a fifth too long |
| `BlitVramVram::processWrite` | with the setting off a copy keeps bit 26 clear for 19 + 2.42 for each pair of pixels, a row: 613 for 16x16. With it on, 50 + 21 a row + 1.26 a pixel: 708 | finding 32: 627 |
| `Poly::drawCycles` | one set-up cost by kind, and rows and pixels by area; no term for the first edge or a left slope | findings 11, 22 and 74 |
| GP1(01h) | a primitive is drawn whole as soon as its words are in | finding 16: the drawing is cut |
| GP1(01h), the time | only a copy's time is ended; after a fill, rectangle or polygon bit 26 stays clear as long as without the reset | finding 16: bit 26 comes back soon after the reset |
| the GP0 decoder, command 03h | has no effect on time | finding 73: up to 15 cycles a row more |
| `FastFill::decoded` | X is always rounded down to 16 | finding 68: right for the new GPU; the PSone rounds to 8 |

### A2. DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/gpu.cpp` and `gpu_sw_rasterizer.inl`.** Its reload of the palette by address and depth, the cost of a flat rectangle's row (from 8 pixels wide on) and the halved time of polygons, rectangles and lines in 480i agree with the consoles. What differs:

| Where | What it does | Consoles |
|---|---|---|
| GP0 write, `case 0x00` | when 16 words wait, it runs the GPU early instead of losing words | finding 17 |
| `HandleFillRectangleCommand` | a fill costs 10 + 5 a row + a twelfth of a cycle a pixel: 671 for 64x64 | finding 73: 592, a sixteenth a pixel |
| the copy handler | 80 + 24 a row and 128 pixels + 1.11 a pixel: 748 for 16x16 | finding 32: 627 |
| `HandleFillRectangleCommand`, 480i with GP0(E1h) bit 10 clear | half the rows are drawn, but the time is that of all rows | finding 52: half the time |
| `UpdateCLUTIfNeeded` | a load costs 16 or 256 | finding 70: 24 or 271 on the new GPU |
| table entry 03h | GP0(03h) does nothing | finding 73 |
| `HandleRenderPolygonCommand` | one set-up cost by kind | finding 11 |
| `DrawRectangle` in the software renderer | each pixel's U is the start plus its column | finding 67: pairs, which shows at odd U. With an X flip the consoles start at U made odd, which shows at even U |
| GP1(01h) | what was already sent to the renderer is drawn whole | finding 16: the drawing is cut |

Neither has the old GPU's costs. Both say so by giving the costs of the "v2" GPU. PCSX-Redux names the SCPH-1001 among the consoles with that GPU. That holds for one of the two SCPH-1001s here; the other has the old GPU (finding 1).

## What cost us the most time

What we believed first, the measurement that showed something else, and the answer. Nobody has to walk into these again.

- **A console that became slow overnight** (findings 73 and 18). From one evening on the first SCPH-5501 drew plain shapes 2 cycles a row slower: a 64x64 rectangle took 2,335 cycles instead of 2,207. GP1(00h) didn't help, so it looked like worn VRAM or a trait of the unit. It was our own test. Its transfer had lost words, the rest was read as commands, and one of them was GP0(03h) with a 2 in it. The new GPU keeps that value until it is written again. Since gpu-tcset sent GP0(03h) = 0, the console has fitted the same laws as the others.
- **The same trap a second time, in small** (findings 74 and 73). In two of three runs of gpu-tri-long the SCPH-7001 and the SCPH-101 read exactly one cycle a row more than the third run and than the SCPH-5501. One cycle a row is what GP0(03h) = 1 does. gpu-tri-scan settled it: a triangle of 16 rows was done after 1,715 to 1,721 cycles on these two, and after 1,700 on all three with GP0(03h) = 0 in front. A test that times drawing should write it itself, whatever ran before.
- **"Display off" isn't "without the picture"** (findings 91, 24 and 26). We timed with GP1(03h) = 1 to have the drawing alone. (Both tests here store the words from compiled code or a loop, but a fill's few cycles for that don't matter in thousands.) The old GPU made that look right, since the picture costs it nothing. On the new GPU a 256x256 fill still took 6,069 cycles, and 5,446 in the vertical blanking. gpu-cut-fill2 shows why: with the display off the new GPU is held up as with a picture 320 wide. Only the blanking is free of it.
- **The fastest of four taken for a state of the console** (finding 26). gpu-scanout draws four times and prints the fastest and the slowest. Some logs had other fastest times than the rest, and we sorted them into two states of VRAM. The slowest times of both groups are the same kind of number: the four starts simply fell on other places of the frame. Only the sprite really depends on what VRAM holds, because it draws it.
- **"A cache line costs 10 cycles"** (finding 77). It fitted every sprite we had looked at, up to 256x256. All of these had an even number of lines a row and 4 or 8 bits, and the check with the big sprite held two errors that cancelled. A second reader tried gpu-spr-mix7's narrow and 15-bit sprites, and it fell apart. A line costs 8. The rest is waiting for the write before it, which shows only if rows with one, two and four lines are timed.
- **One depth for the FIFO** (finding 17). Behind a slow quad 16 words fit, so we wrote 16 for everything. The dots of fifo-burst had said 18 all along, 9 dots of 2 words behind a fill. gpu-fifo-cpuover3 puts a rectangle, a sprite and a quad in front of the same line and gets 18 behind rectangles and 16 behind a quad. So the running command has to be part of any test of the FIFO.
- **The time of a triangle by its area** (findings 74 and 22). A cost for each row and each pixel fitted the right triangles we began with, and missed others of the same area. A flat triangle 320 wide and 16 tall takes 1,438 cycles with its upright side on the left and 1,588 with it on the right. The GPU walks outward from the leftmost vertex, and a row begins to count where the row before it began. The same walk explains which rows outside the drawing area cost time (finding 53).
- **The first drawing of a program is a slow one** (finding 18). GP0(03h) = 0 seemed to be slower than 1, and on the old GPU any other value faster than 0. The test measures 0 first, with nothing in the instruction cache yet. The old GPU ignores the command and shows the same step, which gives it away. Time each thing twice and drop the first.
- **Probes that ran cold** (findings 10, 13, 81 and 85). A test had a function of its own for each number of NOPs and called each two or three times, so that it runs from the instruction cache. But some of these functions lie on the same cache lines as the loop that calls them. They were thrown out on every round, ran from RAM and read too late. The sign was a 1, or four in a row, that came too early, with 0 again behind, on every console alike. We took it for the answer, and so had one limit for both GPUs where there are two (finding 13). Following the program file instruction by instruction (`gpu/cold.js`) shows which ones run cold. One piece of code for every wait, with a counted loop, is safer, but it must not share cache lines with its caller either: gpu-tri-lag2 is written that way and has the fault.
- **Fast downloads that were wrong** (findings 89 and 19). Downloads by DMA2 in blocks of 128 words looked like the fastest way to read VRAM. We had timed them and never compared the words. In blocks over 16 words nearly all of them are wrong, because DMA2 overtakes the GPU's read buffer. A transfer's time means nothing until its data has been checked.


