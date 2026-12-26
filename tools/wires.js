'use strict';
/*
 * tools/wires.js - are the wires between the Pico and the console right? Asks the bridge Pico what it reads on them.
 *
 *   node tools/wires.js --link=127.0.0.1:4000      4000 is the number behind -Port in the bridge window
 *
 * The console must be on, with Unirom's menu on the screen, and the bridge window (tools/serialbridge.ps1) open. It is for the Pico's console port 2. Nothing is sent to the console.
 * IT CANNOT TELL whether RXD and TXD are swapped: the console holds both lines up, so the swap reads the same, and it may still say GOOD. Check these two with a meter before the cable goes into a console.
 * HOW: a rate written to the bridge's second socket (its port + 1) sets the COM port to it; at 1,202 baud the Pico's port 2 sends a line about its pins twice a second. Then back to 115,200.
 */
require('./cli.js')(__filename);
const net = require('net');
const opt = (k, d) => { const a = process.argv.find((x) => x.startsWith('--' + k + '=')); return a ? a.slice(k.length + 3) : d; };
const [host, tcp] = opt('link', '127.0.0.1:4000').split(':'), PORT = +tcp;
const rate = (r) => new Promise((ok, no) => {
  const s = net.connect(PORT + 1, host, () => s.write(String(r)));
  s.setTimeout(5000, () => { s.destroy(); no(new Error('the bridge did not answer')); });
  s.on('data', (b) => { s.destroy(); if (b[0] === 1) ok(); else no(new Error('the bridge refused the rate ' + r)); });
  s.on('error', (e) => no(new Error(`no bridge on ${host}:${PORT} (${e.code}): start tools/serialbridge.ps1 first`)));
});
const listen = (ms) => new Promise((ok) => { let t = ''; const s = net.connect(PORT, host); s.on('data', (b) => { t += b.toString('latin1'); }); s.on('error', () => ok(t)); setTimeout(() => { s.destroy(); ok(t); }, ms); });
/* [the Pico's pin, the wire, what a console with a serial socket reads there] */
const PIN = [11, 12, 14, 15, 16, 17];
const WIRE = [['RXD', null], ['TXD', 1], ['CTS', 1], ['RTS', 0], ['DSR', 1], ['DTR', 0]];
(async () => {
  await rate(1202);
  let text; try { text = await listen(2500); } finally { await rate(115200); }
  const line = text.split(/\r?\n/).filter((l) => /^P2 (?:ARMED|.*=[01 ]+$)/.test(l.trim())).pop();
  if (!line) { console.log('No line from the Pico\'s port 2. Is the bridge window open on the COM port called "PSX SIO1 B"? (tools/picoports.ps1 lists them.)'); process.exit(1); }
  const v = (line.split('=')[1] || '').trim().split(/\s+/).filter(Boolean).map(Number), armed = /ARMED/.test(line);
  if (v.length === 6) WIRE.forEach(([w, want], i) => console.log(`  Pico pin ${PIN[i]}  console's ${w}  reads ${v[i]}${armed || want === null ? '' : v[i] === want ? (w === 'TXD' ? '  as it should, but a swap with RXD reads the same' : '  as it should') : `  SHOULD BE ${want}`}`));
  if (armed) { console.log('GOOD: the Pico found a console on its wires and switched the port on.\n  This does not show whether RXD and TXD are the right way round. Only a meter does.'); process.exit(0); }
  console.log('NOT YET: the port is still switched off. What the readings say:');
  if (v.every((x) => !x)) console.log('  Everything reads 0: the console is off, or no wire reaches it. Look at the GND wire first.');
  else if (v[1] && v[3] && v[5] && !v[2] && !v[4]) console.log('  The two pairs are swapped: exchange the wires CTS and RTS with each other, and DSR and DTR with each other. Console off and unplugged first.');
  else if (!v[1]) console.log("  TXD is low. Unirom's menu is not up yet, or that wire is loose or on the wrong pin. Check with the meter, console off and unplugged.");
  else if (WIRE.every(([, want], i) => want === null || v[i] === want)) console.log('  Every reading is right, but the port is not on yet. Wait a few seconds with Unirom\'s menu on the screen and run this again.');
  else console.log('  Check every wire marked SHOULD BE. A loose plug looks like this too.');
  process.exit(1);
})().catch((e) => { console.log(e.message); process.exit(1); });
