# By console

Each page says what the console reports about itself, what is different on it, and which findings were measured on it. The findings themselves stand in [the chapters](../README.md). One unit is not a model, so the number of units is given everywhere.

| Console | Units | Region its drive gives | BIOS | CD controller | Graphics chip's answer | Logs |
|---|---:|---|---|---|---|---:|
| **[SCPH-1000](SCPH-1000.md)** | 1 | refuses the question | gives no version | 94/09/19 version C0 | no answer | 673 |
| **[SCPH-1001](SCPH-1001.md)** | 2 | for U/C | 2.1 07/17/95 A | 95/07/24 version C1 | no answer / 2 | 2,353 |
| **[SCPH-5000](SCPH-5000.md)** | 1 | for Japan | 2.2 12/04/95 J | 95/07/24 version C1 | 2 | 1,706 |
| **[SCPH-5501](SCPH-5501.md)** | 3 | for U/C | 3.0 11/18/96 A | 97/01/10 version C2 | 2 | 5,080 |
| **[SCPH-7001](SCPH-7001.md)** | 1 | for U/C | 4.1 12/16/97 A | 97/08/14 version C2 | 2 | 3,798 |
| **[SCPH-7501](SCPH-7501.md)** | 2 | for U/C | 4.1 12/16/97 A | 98/06/10 version C3 | 2 | 4,369 |
| **[SCPH-7502](SCPH-7502.md)** | 1 | for Europe | 4.1 12/16/97 E | 98/06/10 version C3 | 2 | 1,744 |
| **[SCPH-9001](SCPH-9001.md)** | 2 | for U/C | 4.1 12/16/97 A | 99/02/01 version C3 | 2 | 2,990 |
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

### Graphics and video

Not compared yet: the chapter says in its text only which consoles differ. Asked for its version, the graphics chip answers: "no answer" on SCPH-1000 and SCPH-1001; "2" on SCPH-1001 #2, SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101; not asked on SCPH-5501 #3 and SCPH-7501 #2.

### Movies (MDEC)

Not compared yet: the chapter says in its text only which consoles differ.

### Sound

Not compared yet: the chapter says in its text only which consoles differ.

### Processor, memory, DMA, timers

Not compared yet: the chapter says in its text only which consoles differ. The processor gives its revision as: "0" on SCPH-1000; "1" on SCPH-1001 and SCPH-1001 #2; "2" on SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101; not asked on SCPH-5501 #3 and SCPH-7501 #2.

### Ports, cards, start-up, other

Not compared yet: the chapter says in its text only which consoles differ.

[The comparison table](../comparison.md) shows the findings behind this.
