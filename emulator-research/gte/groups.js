'use strict';
// tests read as one
const RANDOM = [1, 2, 3, 4, 5, 6, 15, 16, 18, 19, 20, 21, 22, 24, 35, 36, 37, 38, 39, 40, 41, 44, 45, 55, 56, 57, 58, 59, 60, 61, 62, 72, 73, 74, 75, 76, 77, 80, 83, 84, 92].map((n) => 'c' + String(n).padStart(3, '0'));
module.exports = {
  gtwait: ['gtwait1', 'gtwait2', 'gtwait3', 'gtwait4', 'gtwait5', 'gtwait6'], gtecold: ['gtecold1', 'gtecold2', 'gtecold3', 'gtecold4'], lc2: ['lc2mix', 'lc2seg', 'lc2store'],
  irgb: ['ig2_1', 'ig2_2', 'ig2_3', 'ig3_1', 'ig3_2', 'ig3_3', 'ig3_4', 'ig3_5'], gtw: ['gtw3-a000', 'gtw3-a064', 'gtw4-a000', 'gtw4-a064', 'gtw5', 'gtw6-a000', 'gtw6-a064', 'gtw7-a000', 'gtw7-a064'],
  lengths: ['gteabl1', 'gtecold2', 'gtecold3', 'gtecold4', 'lc2mix', 'lc2seg', 'lc2store', 'gtebr', 'gql', 'gwi', 'gwo', 'llwait', 'sxwait', ...RANDOM.filter((t) => !['c015', 'c055', 'c080', 'c084'].includes(t))], // those four have LWC2, SWC2 or moves and no command
  waits: ['gql', 'gwi', 'gwo', 'llwait', 'sxwait'], random: RANDOM,
};
