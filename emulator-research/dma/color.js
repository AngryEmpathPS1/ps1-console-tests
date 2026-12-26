// the colour stage, written from finding M44's text (first edition 44): signed Y Cb Cr -128..127 in, out per depth
const w17 = (v) => ((v + 0x10000) & 0x1ffff) - 0x10000;                       // wraps to 17 bits signed (8 fraction bits)
const lim = (v) => Math.max(-128 * 256, Math.min(128 * 256 - 1, v));
const terms = (cb, cr) => [359 * cr, ((-88 * cb) & ~0x1f) - 183 * cr, 454 * cb];
const px = (y, cb, cr, depth) => terms(cb, cr).map((t) => { const s = lim(w17(256 * y + t)) + 32768; return depth === 24 ? Math.min(255, (s + 0x80) >> 8) : Math.min(31, (s + 0x400) >> 11); });
// signed output, 15 bits: the same sum without the +128, rounded once to 5 bits, at most +15, low five bits kept
const px15s = (y, cb, cr) => terms(cb, cr).map((t) => Math.min(15, (lim(w17(256 * y + t)) + 0x400) >> 11) & 31);
// signed output at 24 bpp: the sum rounded to 8 bits, at most +127
const px24s = (y, cb, cr) => terms(cb, cr).map((t) => Math.min(127, (lim(w17(256 * y + t)) + 0x80) >> 8) & 255);
module.exports = { px, px15s, px24s };
