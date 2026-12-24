// Packs the phone's icons (Google Material Icons, Apache License 2.0) into one small text for Valkyr's window: name, then its shapes. node pc/icons.js
const fs = require('fs'), path = require('path'), dir = path.join(__dirname, '..', 'phone', 'res', 'drawable');
const out = fs.readFileSync(path.join(__dirname, '..', 'phone', 'assets', 'icons.txt'), 'utf8').trim().split(/\s+/).map(n => {
    const x = fs.readFileSync(path.join(dir, 'i_' + n + '.xml'), 'utf8'), p = [...x.matchAll(/<path([^>]*)>/g)].map(m => (/evenOdd/.test(m[1]) ? '!' : '') + /pathData="([^"]*)"/.exec(m[1])[1].replace(/\s+/g, ' ')); return n + '\t' + p.join('\t');
}); fs.writeFileSync(path.join(__dirname, 'src', 'icons.txt'), out.join('\n') + '\n'); console.log(out.length + ' icons');
