'use strict';
/*
 * tools/padmovie.js - a list of button presses as a movie for the TAS player (firmware/pico-tas).
 *
 *   node tools/padmovie.js presses.txt --board=pico2w --out=movie.uf2
 *   --board=pico2w for a Pico 2 W, --board=pico2 for a Pico 2
 *
 * presses.txt: one line a step, how many times the console reads the pad, then the buttons held for so long. Most programs read the pad once a picture: 60 a second (PAL: 50).
 *     600                 ten seconds of nothing
 *     8 DOWN              DOWN held for 8 reads
 *     40
 *     8 CROSS START       two buttons at once
 * Buttons: SELECT L3 R3 START UP RIGHT DOWN LEFT L2 R2 L1 R1 TRIANGLE CIRCLE CROSS SQUARE. A # starts a remark. After the last line nothing is pressed any more.
 * It counts READS, not time: a program that reads the pad twice a picture, or not at all while it loads, uses the list up at another speed.
 * Only a digital pad in port 1. The file it makes goes on the Pico like a firmware file, beside the player that is there already.
 */
require('./cli.js')(__filename);
const fs = require('fs');
const BUTTONS = ['SELECT', 'L3', 'R3', 'START', 'UP', 'RIGHT', 'DOWN', 'LEFT', 'L2', 'R2', 'L1', 'R1', 'TRIANGLE', 'CIRCLE', 'CROSS', 'SQUARE'];
const OFFSET = { pico2: 0x40000, pico2w: 0x100000 }, FAMILY = 0xE48BFF57;   // where each player looks for its movie (pico-tas/main.c, MOVIE_OFFSET); the RP2350's "absolute" family
const opt = (k, d) => { const a = process.argv.find((x) => x.startsWith('--' + k + '=')); return a ? a.slice(k.length + 3) : d; };
function parse(text) {
  const reads = [];
  text.split(/\r?\n/).forEach((l, i) => {
    const w = l.replace(/#.*/, '').trim().split(/[\s,]+/).filter(Boolean); if (!w.length) return;
    const n = +w[0]; if (!Number.isInteger(n) || n < 1) throw new Error(`line ${i + 1}: it starts with how many reads, not "${w[0]}"`);
    let m = 0xFFFF; for (const b of w.slice(1)) { const k = BUTTONS.indexOf(b.toUpperCase()); if (k < 0) throw new Error(`line ${i + 1}: no button "${b}". There are ${BUTTONS.join(' ')}`); m &= ~(1 << k); }
    for (let k = 0; k < n; k++) reads.push(m);
  });
  if (!reads.length) throw new Error('the list is empty'); return reads;
}
function crc32(d) { let c = 0xFFFFFFFF; for (const x of d) { c ^= x; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1)); } return (~c) >>> 0; }
/* the movie in the Pico's flash: 40h bytes of header, then two bytes a read, the buttons as they go over the wire (0 = held) */
function image(reads) {
  const end = (0x40 + reads.length * 2 + 3) & ~3, b = Buffer.alloc(end);
  b.write('PSXTASPK', 0, 'latin1'); b.writeUInt32LE(2, 8); b.writeUInt32LE(0x40, 12); b[0x10] = 1; b[0x12] = 2; b[0x13] = 2;
  b.writeUInt32LE(reads.length, 0x14); b.writeUInt32LE(0x40, 0x1C); b.writeUInt32LE(0x40 + reads.length * 2, 0x20); b.writeUInt32LE(end, 0x30); b.writeUInt32LE(end, 0x34);
  reads.forEach((m, i) => b.writeUInt16LE(m, 0x40 + i * 2)); b.writeUInt32LE(crc32(b.subarray(0x40)), 0x24);
  if (b.length > 0x180000) throw new Error('too long: the player keeps 1.5 MB, about 780,000 reads'); return b;
}
function uf2(img, address) {
  const n = Math.ceil(img.length / 256), out = Buffer.alloc(n * 512);
  for (let k = 0; k < n; k++) { const o = k * 512; [0x0A324655, 0x9E5D5157, 0x2000, address + k * 256, 256, k, n, FAMILY].forEach((v, i) => out.writeUInt32LE(v >>> 0, o + i * 4)); img.copy(out, o + 32, k * 256, Math.min(img.length, k * 256 + 256)); out.writeUInt32LE(0x0AB16F30, o + 508); }
  return out;
}
module.exports = { parse, image, uf2, OFFSET };
if (require.main === module) {
  const file = process.argv.slice(2).find((a) => !a.startsWith('--')), board = opt('board', ''), out = opt('out', 'movie.uf2');
  if (!file || !OFFSET[board]) { console.log('usage: node tools/padmovie.js presses.txt --board=pico2w|pico2 --out=movie.uf2'); process.exit(2); }
  try {
    const reads = parse(fs.readFileSync(file, 'utf8')); fs.writeFileSync(out, uf2(image(reads), 0x10000000 + OFFSET[board]));
    console.log(`${out}: ${reads.length} reads, about ${Math.round(reads.length / 60)} seconds if the pad is read 60 times a second. For a ${board === 'pico2w' ? 'Pico 2 W' : 'Pico 2'}.`);
  } catch (e) { console.log(e.message); process.exit(1); }
}
