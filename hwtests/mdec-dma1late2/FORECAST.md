# hwtests/mdec-dma1late2 - forecast, frozen 2026-12-20 before any console run (zero-reach)

The core: `emu-forecast.txt`, the `next` core (stack 5ba6aa29d2, base v0.377.514) as SCPH-7001. Its mono decoder holds at 45 words out
(MDEC_OUT_FIFO_WORDS: 2 blocks at 8 bpp, 5 at 4 bpp) and steps the rest at MDEC_BLOCK_TICKS (512). D8192 here: 8 bpp n4 moves 16 words
at DMA1's start, then 24 / 32 / 64 over ~700 cycles (END 9286); 4 bpp n8 24 at once, then 32 / 56 / 64 over ~1000 (END 9555).

mdec-dma1late's consoles: 8 bpp n4 at D8192 END - F ~308 (here ~635 there); 4 bpp n8 ~892 (here 884).

Candidates (shapes, from experiments/zr/_mkmonocap.js on mdec-dma1late):
- (h) the hold counted otherwise (blocks, or more words): 8 bpp's first move is then 48-64 words and the drain short - but 3 blocks
  deadlocks 4 bpp and 48 / 56 words break 4 bpp's 892, so not alone.
- (c) the held blocks' clock: the decoder goes on decoding while its output is held (one block buffered inside), so after the first
  DMA1 move the next block is out at once or at half a block (MDEC_MONO_HALF 256), not 512 on: 8 bpp's moves after the first come
  ~256 apart (16 words each half), 4 bpp's at the block clock after the buffered one.
- (d) DMA1's own block cost: the same block times, DMA1 moving each 8-word block sooner: the spacing within a released run changes,
  the block times do not.
Which: the consoles' move times after F at 8 bpp n2 / n3 / n4 and 4 bpp n4 / n8 against the depth and the blocks left.
