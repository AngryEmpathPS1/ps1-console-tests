# mdec-rules: the forecast, frozen before any console run (2026-12-23, the MDEC session)

PREDICTED.txt is the core (v0.377.547 + land_mdecarith + land_mdscbase). Below, per row: the core, the other answer, and which one I expect.
What was tried before (tools/tried.js): the word clock over 32 words (land_md32out, v0.377.503), the input unit (land_mdin32, 508), the enable mask (land_mdoe, 483),
the cut Cb block (529). None of them ran these cases.

| row | the core | the other answer | expected on the console |
|---|---|---|---|
| F d3 | 1964 at 8, 16, 32 and 64 words | later with length, as at 24 bpp (8 -> 32 words: +36 there on three consoles) | the other: 32 words later than 8 by 20-40 |
| F d2 (control) | 1780 / 1799 | - | ~+36 from 8 to 32 words, as mdec-y12pad |
| S | status and data both the same at 8 and 32 words | only the status later at 32; or both later | the status later at 32 (y12pad), the data the same |
| G gap 4000 / 6000 | words 33 and 65 when the rest lands / ~1,190 on | word 33 at least one block's decode (512) behind the rest | the other: word 33 at rest + 500 or more |
| K colour k = 0, 3, 4, 5, 6 | idle (8604, 8601, 8602, 8603), the half block lost | busy (A6xx) as at k = 1, 2 | the other: busy for every cut |
| K mono k = 0, 1, 2 | idle, 8204 | busy | the other |
| Z dc 100, -100 | other hashes than dc 0's | dc 0's hash (a zero entry gives nothing, as for an AC) | the other |
| P read 1, 4, 40 | DMA1 ends on 96 zeros, one address, the FIFO not moved | the real words, placed on from where the CPU stopped, or DMA1 waits | not zeros. Which of the two: no forecast |
| P read 32 | Y2 lands as quadrant 0 | Y2 lands as quadrant 1 (words 4-7, 12-15 ... from the base) | the other, weakly (psx-spx: the status's block number goes to DMA1) |
| O d3 32x5 (control) | waits after 128 words | - | waits |
| O d3 24x6 | done; 16 zeros, 200h apart | waits; or zeros in one place | no zero past the picture |
| O d2 64x5 | done; zeros 300h apart | waits | waits |
| O d2 48x16 (the word total right) | 429 words outside the 3,072 bytes | every pixel word in the picture | the other |
| E d0, d3 | DMA1 still waits after the enable | it starts | it starts |
| T 16 then 32 | the scale table never ends (B004000F) | it ends (8004FFFF) | it ends |
| T 32 then 32 (control) | - | - | the luma table's 16 left-over words read as commands; both end |
| W | A6047FFF, no words taken | 8000h words asked for, the 8 taken | the other, weakly |

A row right on both consoles and both repeats decides its rule; one that splits decides nothing.
