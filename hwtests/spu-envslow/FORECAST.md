# spu-envslow: the forecast, before any console ran it (spu-fuzz, 2026-12-25)

- **Control:** rates 58h-67h, both levels, read as the core reads them (spu-envring measured even shifts), and mode 2 at 78h, level F, holds still (spu-envring's S 4f on eight consoles).
- **The question:** mode 2, 79h, level F climbs by 5.25 (6 x 7000h / 8000h) every 32 samples, as fuzz-spu-ring's id 413 does. Which of 74h-7Eh do so too is not known.
  If the release bits matter, only the rows with 34h climb.
- **Level 5 (below 6000h)** and the linear modes hold still at 6Ch and up if the climb belongs to the quarter speed above 6000h.
- Dead before the run: the shift taken modulo 16 after adding 2 (it would give 78h the same 32 samples, and spu-envring reads none).
