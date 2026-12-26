'use strict';
/* tools/cli.js - for every tool here: --help prints its own header comment and stops, and a flag the tool does not know (a misspelled --lock, say) stops it before anything runs. Known is every word that stands in the
 * tool's own code as 'word' or '--word'. */
const fs = require('fs'), path = require('path');
module.exports = (file) => {
  if (!require.main || path.resolve(require.main.filename) !== path.resolve(file)) return;
  const args = process.argv.slice(2), src = fs.readFileSync(file, 'utf8');
  if (!args.some((a) => a === '--help' || a === '-h')) {
    const code = src.replace(/\/\*[\s\S]*?\*\//g, ''), bad = args.filter((a) => a.startsWith('-')).map((a) => a.split('=')[0]).filter((a) => !code.includes(`'${a.replace(/^-+/, '')}'`) && !code.includes(`'${a}'`) && !code.includes(`'${a}=`));
    if (!bad.length) return;
    console.error(`${path.basename(file)}: unknown flag ${bad.join(' ')} - nothing was run. --help lists the flags.`); process.exit(2);
  }
  const m = /\/\*([\s\S]*?)\*\//.exec(src);
  console.log(m ? m[1].split('\n').map((l) => l.replace(/^\s*\* ?/, '')).join('\n').trim() : 'no help in this file');
  process.exit(0);
};
