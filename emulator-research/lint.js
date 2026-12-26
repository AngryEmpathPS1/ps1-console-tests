// Every numeral of the page must be a number of the same finding in the chapter's json. Names are not numbers: console models, interrupt and chip names, hex values (they are checked as quotes),
// addresses on the disc, dates, 1x / 2x, references to findings, bits, commands. Used by check.js. lint(page text, findings) -> the numerals nobody accounts for.
const UNIT = /^(1000|1001|5000|5501|7001|7501|7502|9001|101)$/;
let VOICE = /$^/; // names for things that have a number: the sound chapter's (voice 1, type 3, shift 12) and the drawing chapter's (shifts 1 to 3, blocks 2)
const strip = (s) => s.replace(VOICE, ' ').replace(/`[^`]*`/g, ' ').replace(/\[([^\]]*)\]\([^)]*\)/g, '$1').replace(/^Evidence:.*$/, ' ').replace(/^Left out:.*$/, (x) => x.replace(/×\d+/g, ' ')).replace(/^#+ [DMY]?\d+\. /, ' ').replace(/^  - [DMY]?\d+: /, ' ')
  .replace(/\b(cd|ps1|gpu|spu|dma|fuzz)[-_][a-z0-9-]*[a-z0-9]\b/g, ' ').replace(/\d{4}-\d\d-\d\d/g, ' ').replace(/\b\d\d\/\d\d\/\d\d( [AEJ])?\b|\ba1\/03\/06\b/g, ' ').replace(/\bSCPH-\d+/g, ' ').replace(/\b(CX[AD]|SC)\w+/g, ' ')
  .replace(/#\d/g, ' ').replace(/\bINT\d\b/g, ' ').replace(/\bC[0-3]\b/g, ' ').replace(/\bPU-\d+/g, ' ').replace(/\b(DMA|Timer |Disc |index |VRAM|K-|issue )\d+/g, ' ').replace(/GameDay 2001|E1M1|no\$psx [\d.]+|commit [0-9a-f]+/g, ' ')
  .replace(/\b[0-9A-F]{2,8}h\b/g, ' ').replace(/\b0[0-9A-F]h\b/g, ' ').replace(/1F80\w+h(\.Index\d)?/g, ' ').replace(/\b[Ff]indings? \d+(?:(?:,| and| to) \d+)*('s)?/g, ' ').replace(/\bbits? \d+( (or|and) (bit )?\d+)?/g, ' ').replace(/\bFindings \d+ to \d+/g, ' ')
  .replace(/\b\d\d:\d\d(:\d\d)?\b|:\d\d\b/g, ' ').replace(/\b[12]x\b/g, ' ').replace(/\bTest \d\d\b/g, ' ').replace(/\bv?4\.1 |\b3\.0 |\b2\.[12] |\b4\.5 /g, ' ');
const nums = (s) => [...strip(s).matchAll(/(?<![\w.,])[-+]?(\d[\d,]*(?:\.\d+)?)/g)].map((m) => m[1].replace(/,$/, ''));
const bare = (s) => String(s).replace(/[-+](?=\d)/g, '');
module.exports = (page, finds, name) => { VOICE = name === 'system' ? /\b(?:(?:cpu|gte|exp1|exp|at|bus|mem|state|machine|rom|bios|mdec|print)[-_][a-z0-9-]*[a-z0-9]\b|([Vv]oices?|[Tt]ypes?|[Ff]ilters?|[Ss]hifts?|[Bb]locks?) \d+(?:(?:,| and| to| or) \d+)*\b)/g : name === 'gte' ? /\b(?:(?:cpu|gte|pair|warm|cold|j9lad)[-_][a-z0-9-]*[a-z0-9]\b|([Vv]oices?|[Tt]ypes?|[Ff]ilters?|[Ss]hifts?|[Bb]locks?) \d+(?:(?:,| and| to| or) \d+)*\b)/g : name === 'spu' || name === 'gpu' || name === 'dma' || name === 'time' ? /\b(?:(?:t0|t1|t02|timer1?|pal|line|gp1|vblank|sio1)-[a-z0-9-]*[a-z0-9]\b|([Vv]oices?|[Tt]ypes?|[Ff]ilters?|[Ss]hifts?|[Bb]locks?) \d+(?:(?:,| and| to| or) \d+)*\b)/g : /$^/;
  const bad = []; const by = {}; for (const f of finds) by[f.id] = f;
  let f = by.intro, have = new Set();
  const set = () => { have = new Set(); for (const n of f.numbers) { if (n.kind === 'runs') continue; if (n.kind === 'sure') { have.add(String(n.shown.units)); have.add(String(n.shown.runs)); continue; } if (n.shown === undefined) continue; for (const t of nums(' ' + n.shown)) have.add(t); have.add(bare(n.shown)); have.add(bare(n.shown).replace(/[Mk%]$/, '')); } };
  set(); let toc = false, fence = false; // a fenced block holds a formula or a table of the chip: running the rule checks it (spu/voice.js, spu/reverb.js), not a look into a log
  for (const L of page.split('\n')) {
    if (/^```/.test(L)) { fence = !fence; continue; } if (fence) continue;
    let m; if ((m = /^### ([DMY]?\d+)\. /.exec(L))) { f = by[m[1]]; set(); toc = false; } else if (/^## /.test(L)) { toc = /Contents/.test(L); const k = Object.keys(by).find((x) => x.endsWith('"' + L.slice(3) + '"')); if (k) { f = by[k]; set(); } }
    if (toc) continue; if (/^\|[-|]+$/.test(L)) continue;
    for (const t of nums(L)) if (!have.has(t) && !UNIT.test(t)) bad.push(f.id + ': ' + t + ' in "' + L.slice(0, 90) + '"');
  }
  return bad;
};
