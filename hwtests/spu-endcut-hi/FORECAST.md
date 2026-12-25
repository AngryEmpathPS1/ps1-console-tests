# spu-endcut-hi: the forecast, before any console ran it (spu-fuzz, 2026-12-25)

This core's last sound stops falling with pitch where the decoder, at one read a sample, is the limit: 8 blocks 62 from 3E00h up, 12 blocks 90 from 3E80h up, 1 block 13 everywhere.
- **Known before:** fuzz-spu's 67.3 (8 blocks, 3F66h) stops one sample earlier than this core on all consoles, so 8 blocks at 3F66h reads 61 here, given a first sound at 9.
- **A, the player overtakes the decoder:** the voice falls silent when its four taps would pass the last decoded sample. Then only the long rows at the top pitches are short: 1-3 blocks as the core, more missing with more blocks.
- **B, the decoder is a read ahead at the start:** every row the decoder limits is one short, 1 block included.
- The control: 2E00h and 3000h as the core, both classes (spu-endcut, 168 of 168).
