# cd-dma3grid: forecast, frozen before the console run (2026-12-18, spu-fuzz)

Exe: experiments/spuwgap/cd-dma3grid-ea6b4692.exe. The core's run: emu-forecast-next.txt (next feec0a1822 = v0.377.502 +
land_spuoddstart, as the SCPH-7001; `node hwtests/run.js cd-dma3grid --disc --ntsc --settle=600 --frames=12000 --quiet=6000`).

## What the core says

- **Every probe (D, C, R, W, G) waits the whole transfer, at every N (0-8) and every K.** t is about 790 (783-815) against end
  about 810.
- **The bare timer read (T) beats the transfer at N0-N3** (t 6, 6, 7, 8) and waits from N4. That is CD_DMA_FREE 5, the same at
  every K.
- **Stores wait like loads.** W (uncached RAM sw) and G (GP0 sw) read about 790 at N0.

## What the console has shown before

- cd-dma3free on the 7001 x3, a 32-word unchopped DMA3: every region waits at N0, beats at N2 (7) and waits at N4 (787).
- The fuzz ladder (r495): a CD status read two instructions after the CHCR store beats on the 7001; the GP0 store after it pays the
  transfer (900012-309 op 2 −1539, op 3 +1542).

## The candidate shapes

- **H1, a cycle window from the store.** A probe beats inside a fixed window of N, the same window at every K, with the same N0 wait
  on every row. Stores (W, G) either share it or wait throughout.
- **H2, the line position.** The window moves with K. A K step of one nop moves the CHCR store and the probe 4 bytes in the
  16-byte line, so the edge shifts by about one N per K step, or jumps where the store and the probe fall in different lines.
- **Shared by both:** T beats from N0 (the timer is on-die, and its N0 row is the store's own shadow); a probe that beats reads t of
  about 6 to 12; one that waits reads about the transfer, roughly 790.
- **Store or load, what the ladder implies:** the CD read beats while the GP0 store pays the wait. So G should wait at every N where
  C beats; if G beats too, the ladder's +1542 at gp0 has another cause.
- **Not modelled by either:** a read in the beat window that comes back with the CHCR store's shadow cost, a t of about 20 to 60
  rather than 6. That would mean the window is the write queue's drain, not the DMA's take.

## The read

SCPH-7001 x3 (console-logs/2026-12-18-SCPH-7001-cddma3grid-r1..r3): all three runs give the same beat / wait pattern in every row.
- **Loads match the core exactly.** D, C and R wait the whole transfer at every N and K; T beats at N0-N3 (6, 6, 7, 8), as forecast.
- **Stores do not.** W (uncached RAM sw) beats at N0 and G (GP0 sw) at N0-N1, t 6 / 8, then both wait. The core waits from N0. That
  is 12 of 216 cells, the same at every K and in every run.
- **H1, not H2.** K moves nothing: at this code the window is a cycle count from the CHCR store, not the line position.
- **The ladder's stat beat is NOT reproduced.** The CD read waits at N1, the ladder's distance, at every K. So r3 900012-309's −1539
  at the stat read and +1542 at the GP0 op need something this grid lacks: the GTE command between them (op 1, cmd 20h), or the
  host's end code. Next round: that GTE op between the store and the probe, and chopped CHCRs (the CD session's ask for its pattern 2).
- **The store window, as a shape:** a store issued before the DMA's take (CD_DMA_TAKE, 3 after the CHCR store lands) goes into the
  write queue and the CPU runs on; one issued after the take waits for the transfer. The I/O store's window is one slot longer than
  the RAM store's.
