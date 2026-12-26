'use strict';
// tests read as one body of rows
const T = (...a) => a.map((n) => 'gpu-shape-time' + (n === 1 ? '' : n)), R = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i);
module.exports = {
  'G:setup2': T(3, 7, 8, 9), 'G:quad': ['gpu-tex-join4', 'gpu-tex-join5', 'gpu-tex-join7', 'gpu-tex-join8', 'gpu-tex-join9'], 'G:trimore': ['gpu-tri-edges', 'gpu-tri-height', 'gpu-tri-orient', 'gpu-tri-slope', 'gpu-tri-wide', 'gpu-tri-long'], 'G:pause': T(56, 57, 58, 59),
  'G:rect': T(1, 18, 24, 26), 'G:semirect': T(1, 24, 34, 35, 36, 37), 'G:sprite': T(1, 2, 24, 41), 'G:fill': T(1, 2), 'G:copy': T(2, 26, 27),
  'G:whc': ['gpu-wh', 'gpu-whv'], 'G:wh': ['gpu-wh', 'gpu-whv', 'gpu-whv2'], 'G:setup': T(5, 6, 18, 19, 21, 25, 28, 29, 30, 31, 32, 33, 38, 39),
  'G:spread': T(1, 3, 4, 5, 6, 11, 18, 21, 24, 60, 61, 62), 'G:line': T(11, 60, 61, 62, 64),
  'G:triflat': T(2, 3, 4, 5, 6, 18, 19, 21, 23, 28, 29, 30, 31, 32, 33, 38, 39), 'G:trifit': T(3, 4, 5), 'G:triheld': T(2, 6, 18, 19, 21, 23, 28, 29, 30, 31, 32, 33, 38, 39),
  'G:trigour': T(2, 3, 4, 6, 18, 20, 21, 22, 23, 28, 29, 41, 42, 45, 49, 50), 'G:tritex': T(2, 3, 6, 22, 42, 45), 'G:trisemi': T(3, 4, 6, 20, 21, 25, 28, 29, 30, 31, 33, 38), 'G:trisgour': T(3, 6, 20, 41, 42, 45, 49, 50),
};
