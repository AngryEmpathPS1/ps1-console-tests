# By console

Each page says what the console reports about itself, what is different on it, and which findings were measured on it. The findings themselves stand in [the chapters](../README.md). One unit is not a model, so the number of units is given everywhere.

| Console | Units | Region its drive gives | BIOS | CD controller | Graphics chip's answer | Logs |
|---|---:|---|---|---|---|---:|
| **[SCPH-1000](SCPH-1000.md)** | 1 | refuses the question | gives no version | 94/09/19 version C0 | no answer | 682 |
| **[SCPH-1001](SCPH-1001.md)** | 2 | for U/C | 2.1 07/17/95 A | 95/07/24 version C1 | no answer / 2 | 2,378 |
| **[SCPH-5000](SCPH-5000.md)** | 1 | for Japan | 2.2 12/04/95 J | 95/07/24 version C1 | 2 | 1,706 |
| **[SCPH-5501](SCPH-5501.md)** | 3 | for U/C | 3.0 11/18/96 A | 97/01/10 version C2 | 2 | 5,103 |
| **[SCPH-7001](SCPH-7001.md)** | 1 | for U/C | 4.1 12/16/97 A | 97/08/14 version C2 | 2 | 3,854 |
| **[SCPH-7501](SCPH-7501.md)** | 2 | for U/C | 4.1 12/16/97 A | 98/06/10 version C3 | 2 | 4,389 |
| **[SCPH-7502](SCPH-7502.md)** | 1 | for Europe | 4.1 12/16/97 E | 98/06/10 version C3 | 2 | 1,744 |
| **[SCPH-9001](SCPH-9001.md)** | 2 | for U/C | 4.1 12/16/97 A | 99/02/01 version C3 | 2 | 3,020 |
| **[SCPH-101](SCPH-101.md)** | 1 | for U/C | 4.5 05/25/00 A | a1/03/06 version C3 | 2 | 1,443 |

## Which consoles are alike

Part by part, because two consoles can have the same graphics chip and different CD drives. A group follows from the findings alone: consoles are together when no finding measured on both names a difference between them. "No difference found" is not "the same": it counts only what was measured.

### CD drive

- **SCPH-1001**: stands apart. Its nearest is the SCPH-5000, from which it differs in 2 of the 48 findings measured on both (46, 48). In all of these it read a disc from another region, so the cause may be the disc and not the console.
- **SCPH-5000**: stands apart. Its nearest is the SCPH-1001, from which it differs in 2 of the 48 findings measured on both (46, 48). In all of these it read a disc from another region, so the cause may be the disc and not the console.
- **SCPH-5501 and SCPH-5501 #2**: no difference found between them. 50 of the 71 findings were measured on all of them.
- **SCPH-7001**: stands apart. Its nearest is the SCPH-5501, from which it differs in 1 of the 53 findings measured on both (48).
- **SCPH-7501, SCPH-7501 #2, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 36 of the 71 findings were measured on all of them.
- **SCPH-7502**: stands apart. Its nearest is the SCPH-7501 #2, from which it differs in 3 of the 55 findings measured on both (27, 53, 41). In all of these it read a disc from another region, so the cause may be the disc and not the console.
- **SCPH-1000**: only 5 of the 71 findings were measured on it, too few to put it with any other.
- **SCPH-1001 #2**: only 2 of the 71 findings were measured on it, too few to put it with any other.
- **SCPH-5501 #3**: not measured.

### Graphics

- **SCPH-1000, SCPH-1001, SCPH-1001 #2, SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-5501 #3, SCPH-7001, SCPH-7501, SCPH-7501 #2, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 0 of the 78 findings were measured on all of them.

### Movies (MDEC)

- **SCPH-1000**: stands apart. Its nearest is the SCPH-5000, from which it differs in 2 of the 10 findings measured on both (M44, M59).
- **SCPH-1001, SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 10 of the 21 findings were measured on all of them.
- **SCPH-1001 #2**: not measured.
- **SCPH-5501 #3**: not measured.
- **SCPH-7501 #2**: only 7 of the 21 findings were measured on it, too few to put it with any other.

### Sound

- **SCPH-1000 and SCPH-1001**: no difference found between them. 63 of the 74 findings were measured on all of them.
- **SCPH-5501 #2**: stands apart. Its nearest is the SCPH-7001, from which it differs in 1 of the 67 findings measured on both (68).
- **SCPH-7001**: stands apart. Its nearest is the SCPH-5501 #2, from which it differs in 1 of the 67 findings measured on both (68).
- **SCPH-7502, SCPH-9001 and SCPH-101**: no difference found between them. 57 of the 74 findings were measured on all of them.
- **SCPH-1001 #2**: only 7 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-5000**: only 37 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-5501**: only 51 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-5501 #3**: only 5 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-7501**: only 57 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-7501 #2**: only 17 of the 74 findings were measured on it, too few to put it with any other.
- **SCPH-9001 (borrowed)**: only 37 of the 74 findings were measured on it, too few to put it with any other.

### Processor and memory

- **SCPH-1000**: stands apart. Its nearest is the SCPH-1001, from which it differs in 1 of the 48 findings measured on both (64).
- **SCPH-1001 and SCPH-1001 #2**: no difference found between them. 1 of the 54 findings were measured on all of them.
- **SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7501 #2, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 2 of the 54 findings were measured on all of them.
- **SCPH-5501 #3**: not measured.

### 3D math (GTE)

- **SCPH-1000**: stands apart. Its nearest is the SCPH-1001, from which it differs in 5 of the 23 findings measured on both (59, 60, 63, 48, 71).
- **SCPH-1001, SCPH-1001 #2, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502 and SCPH-101**: no difference found between them. 7 of the 26 findings were measured on all of them.
- **SCPH-5000**: only 8 of the 26 findings were measured on it, too few to put it with any other.
- **SCPH-5501 #3**: only 3 of the 26 findings were measured on it, too few to put it with any other.
- **SCPH-7501 #2**: only 3 of the 26 findings were measured on it, too few to put it with any other.
- **SCPH-9001**: only 16 of the 26 findings were measured on it, too few to put it with any other.
- **SCPH-9001 (borrowed)**: only 8 of the 26 findings were measured on it, too few to put it with any other.

### DMA

- **SCPH-1000 and SCPH-1001**: no difference found between them. 9 of the 13 findings were measured on all of them.
- **SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 6 of the 13 findings were measured on all of them.
- **SCPH-1001 #2**: not measured.
- **SCPH-5501 #3**: not measured.
- **SCPH-7501 #2**: only 2 of the 13 findings were measured on it, too few to put it with any other.

### Timers and screen timing

- **SCPH-1000 and SCPH-1001**: no difference found between them. 21 of the 25 findings were measured on all of them.
- **SCPH-1001 #2**: stands apart. Its nearest is the SCPH-1000, from which it differs in 2 of the 6 findings measured on both (5, 55).
- **SCPH-5000**: stands apart. Its nearest is the SCPH-5501, from which it differs in 1 of the 13 findings measured on both (5).
- **SCPH-5501, SCPH-5501 #2, SCPH-7501, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 18 of the 25 findings were measured on all of them.
- **SCPH-7001**: stands apart. Its nearest is the SCPH-5501, from which it differs in 1 of the 19 findings measured on both (59).
- **SCPH-7502**: stands apart. Its nearest is the SCPH-1001 #2, from which it differs in 3 of the 6 findings measured on both (5, 58, 59).
- **SCPH-5501 #3**: only 1 of the 25 findings were measured on it, too few to put it with any other.
- **SCPH-7501 #2**: only 2 of the 25 findings were measured on it, too few to put it with any other.

### Controllers, cards, serial port

- **SCPH-5501 #2**: stands apart. Its nearest is the SCPH-7501 #2, from which it differs in 1 of the 4 findings measured on both (26).
- **SCPH-7001**: stands apart. Its nearest is the SCPH-7501 #2, from which it differs in 2 of the 4 findings measured on both (2, 26).
- **SCPH-7501 #2**: stands apart. Its nearest is the SCPH-5501 #2, from which it differs in 1 of the 4 findings measured on both (26).
- **SCPH-101**: stands apart. Its nearest is the SCPH-7501 #2, from which it differs in 1 of the 4 findings measured on both (26).
- **SCPH-1000**: only 4 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-1001**: only 11 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-1001 #2**: only 1 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-5000**: only 4 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-5501**: only 8 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-5501 #3**: only 3 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-7501**: only 9 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-7502**: only 9 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-9001**: only 15 of the 33 findings were measured on it, too few to put it with any other.
- **SCPH-9001 (borrowed)**: only 3 of the 33 findings were measured on it, too few to put it with any other.

### Start-up and memory control

- **SCPH-1000**: stands apart. Its nearest is the SCPH-7501 #2, from which it differs in 1 of the 7 findings measured on both (Y2).
- **SCPH-1001**: stands apart. Its nearest is the SCPH-1001 #2, from which it differs in 1 of the 4 findings measured on both (Y2).
- **SCPH-1001 #2**: stands apart. Its nearest is the SCPH-1001, from which it differs in 1 of the 4 findings measured on both (Y2).
- **SCPH-5000**: stands apart. Its nearest is the SCPH-5501, from which it differs in 1 of the 4 findings measured on both (Y1).
- **SCPH-5501**: stands apart. Its nearest is the SCPH-5000, from which it differs in 1 of the 4 findings measured on both (Y1).
- **SCPH-5501 #2**: stands apart. Its nearest is the SCPH-5501, from which it differs in 1 of the 5 findings measured on both (Y2).
- **SCPH-7001 and SCPH-9001**: no difference found between them. 5 of the 12 findings were measured on all of them.
- **SCPH-7501 and SCPH-9001 (borrowed)**: no difference found between them. 4 of the 12 findings were measured on all of them.
- **SCPH-7501 #2**: stands apart. Its nearest is the SCPH-1000, from which it differs in 1 of the 7 findings measured on both (Y2).
- **SCPH-7502**: stands apart. Its nearest is the SCPH-5501 #2, from which it differs in 2 of the 6 findings measured on both (Y1, Y4).
- **SCPH-101**: stands apart. Its nearest is the SCPH-5501 #2, from which it differs in 1 of the 6 findings measured on both (Y1).
- **SCPH-5501 #3**: only 3 of the 12 findings were measured on it, too few to put it with any other.

[The comparison table](../comparison.md) shows the findings behind this.
