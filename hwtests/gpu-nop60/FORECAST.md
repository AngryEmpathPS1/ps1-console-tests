# gpu-nop60: what is expected, written before any console ran it (2026-12-26, GPU timing 2; exe 6e55cb6b7d5d)
From gpu-copy-take2's S rows (four consoles): op 60h busy, M 64 leaves bit 26 clear and ONE more word sets it (32 words left in the ring and the decoder, ten rectangles and two words), so gpu-nop as written hangs.
M 63: clear as well (31 left: ten and one: 2 words). M 65: set (33 = eleven). M 66: clear (2 words). 00h always set. 03h always set.
If M 64 reads b26 1 here and 0 in the S rows, the time between the words or GP1(04h) = 1 matters, and land_copytake is not finished. All units alike.
