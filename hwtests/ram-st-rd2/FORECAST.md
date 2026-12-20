# hwtests/ram-st-rd2 - forecast, frozen 2026-12-19 before any console run (zero-reach)

The core's rows: `emu-forecast.txt`, the `next` core (stack 5ba6aa29d2, base v0.377.514) as SCPH-7001. The code buffer landed at
80014000, I-cache index 0, clear of the harness code (trial / edge / now / spin / runK at 8001081c-800109c8). The arms' minima (w0 g0, N / W):
cold 64 / 67, warm 31 / 33 (no fill), A (lines 1-3 evicted) 44 / 46, B (lines 4-6 evicted) 46 / 48.

Per arm, the hits by o = t0 mod 256 (`node experiments/zr/p13/rd2win.js hwtests/ram-st-rd2/emu-forecast.txt`; o is the core's own
clock, a console's is shifted by one constant R per boot):
- N warm: none (an on-die read alone never meets a refresh: refresh-io).
- N A: one window ~19 cycles wide, +4 (one +1 at its end). N B: a window ~21 wide, +4 with +5 / +6 at its start and +3 at its end.
- N C: one window ~75 wide (the 8-line stream), +4 throughout.
- W (sw at line 7): the same windows, plus the store's own: +1..+10 near the store (W warm at o 254-0, W A at 244-247, W B at 237-238 / 245).

What each outcome says:
- **The consoles' N A / N B windows cost +6 where these are +4** (ram-st-rd1's warm arm, already seen there): a refresh met by an
  isolated 3-line stream costs 2 more than the core's queue-placed refresh (skipRef / CB_RQ). The window's WIDTH and where in it the
  +6 sits (the first line's fill, the middle, the last) give the rule: is it the refresh's own 5 + 1 against the next fill's request
  (refresh-cold's "the access it held starts a cycle after its 5"), or the burst being cut?
- **N C windows +4 on the consoles, as here** (ram-st-rd1's cold N agreed 83 / 9 / 9 against 87 / 8 / 5 %): then the difference is
  where the stream ends (A / B: cached code after the third line) - a refresh after the stream's last fill is free here, not there?
- **N warm with hits on the consoles**: an on-die read does meet the refresh (against refresh-io) - not expected.
- The store windows: whether the consoles' +6 in ram-st-rd1's cold stores is the store's (W warm hits) or the stream's.
