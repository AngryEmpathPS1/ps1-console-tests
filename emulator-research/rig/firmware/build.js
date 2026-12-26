'use strict';
/*
 * emulator-research/rig/firmware/build.js - builds the Pico firmwares in this folder with Docker. Nothing is installed on your computer but the Docker image (about 4 GB).
 *
 *   node emulator-research/rig/firmware/build.js pico-serial                    the .uf2 files, into firmware/pico-serial/build/
 *   node emulator-research/rig/firmware/build.js pico-serial --board=pico2_w    for one board only: pico2 or pico2_w
 *   node emulator-research/rig/firmware/build.js all
 *
 * The first run makes the image psx-pico-build from pico-tas/Dockerfile, which takes a while. The folders are copied to a temporary place without spaces in its path first: Docker cannot take one with spaces.
 * If yours has a space in it, set PSX_PICOBUILD to a folder that has none.
 */
const fs = require('fs'), path = require('path'), { spawnSync } = require('child_process');
const TARGETS = { 'pico-serial': ['pico2', 'pico2_w'], 'pico-tas': ['pico2', 'pico2_w'], 'pico-dbcap': ['pico2'], 'pico-audio': ['pico2'], 'pico-sync': ['pico2', 'pico2_w'] };
const args = process.argv.slice(2), one = (args.find((a) => a.startsWith('--board=')) || '').slice(8), want = args.filter((a) => !a.startsWith('--')), names = want[0] === 'all' ? Object.keys(TARGETS) : want;
if (!names.length || names.some((n) => !TARGETS[n]) || (one && !/^pico2(_w)?$/.test(one))) { console.log('Which one? ' + Object.keys(TARGETS).join(', ') + ' or all; --board=pico2 or --board=pico2_w'); process.exit(2); }
const TMP = process.env.PSX_PICOBUILD || path.join(require('os').tmpdir(), 'psx-pico-build');
if (/\s/.test(TMP)) { console.log(`"${TMP}" has a space in it. Set PSX_PICOBUILD to a folder without one, for example PSX_PICOBUILD=/pico-build`); process.exit(2); }
const docker = (a, show) => spawnSync('docker', a, { encoding: 'utf8', maxBuffer: 1 << 26, stdio: show ? 'inherit' : 'pipe', env: { ...process.env, MSYS_NO_PATHCONV: '1' } });
const up = docker(['version', '--format', '{{.Server.Version}}']); if (up.error || up.status !== 0) { console.log('Docker does not answer. Install Docker Desktop and start it.'); process.exit(1); }
if (docker(['image', 'inspect', 'psx-pico-build']).status !== 0) {
  console.log('Making the image psx-pico-build (once) ...'); const d = path.join(TMP, 'image'); fs.mkdirSync(d, { recursive: true }); fs.copyFileSync(path.join(__dirname, 'pico-tas', 'Dockerfile'), path.join(d, 'Dockerfile'));
  if (docker(['build', '-t', 'psx-pico-build', '-f', path.join(d, 'Dockerfile'), d], true).status !== 0) { console.log('The image could not be made.'); process.exit(1); }
}
/* two .uf2 files hold the same program: the same bytes at the same addresses, but for the day of the build, which the SDK writes into each */
const flat = (u) => { const m = []; for (let o = 0; o + 512 <= u.length; o += 512) m.push([u.readUInt32LE(o + 12), u.subarray(o + 32, o + 32 + u.readUInt32LE(o + 16)).toString('latin1')]); return m.sort((x, y) => x[0] - y[0]).map((x) => x[1]).join('').replace(/(Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ \d]\d 20\d\d/g, 'day'); };
const same = (a, b) => flat(a) === flat(b);
let failed = 0;
for (const n of names) {
  const src = path.join(TMP, n, 'src'), out = path.join(TMP, n, 'out'), dest = path.join(__dirname, n, 'build');
  for (const d of [src, out]) { fs.rmSync(d, { recursive: true, force: true }); fs.mkdirSync(d, { recursive: true }); }
  for (const f of fs.readdirSync(path.join(__dirname, n), { withFileTypes: true })) if (f.isFile() && !/\.uf2$/.test(f.name)) fs.copyFileSync(path.join(__dirname, n, f.name), path.join(src, f.name));
  for (const b of TARGETS[n].filter((x) => !one || x === one)) {
    const r = docker(['run', '--rm', '-v', src + ':/src', '-v', out + ':/out', 'psx-pico-build', 'bash', '-c', `cmake -S /src -B /tmp/b -G Ninja -DPICO_BOARD=${b} > /tmp/log 2>&1 && cmake --build /tmp/b --parallel 2 >> /tmp/log 2>&1 && for f in /tmp/b/*.uf2; do cp $f /out/$(basename $f .uf2)_${b}.uf2; done || { tail -40 /tmp/log; exit 1; }`]);
    if (r.status !== 0) { failed++; console.log(`${n} for ${b}: FAILED\n${r.stdout}${r.stderr}`); }
  }
  fs.mkdirSync(dest, { recursive: true });
  for (const f of fs.readdirSync(out)) {
    const d = fs.readFileSync(path.join(out, f)), ours = path.join(__dirname, n, f); fs.writeFileSync(path.join(dest, f), d);
    console.log(`${n}/build/${f}` + (!fs.existsSync(ours) ? '' : same(d, fs.readFileSync(ours)) ? '  the same program as the ready-made file (the date inside is left out of the comparison)' : '  NOT the same program as the ready-made file'));
  }
}
process.exit(failed ? 1 : 0);
