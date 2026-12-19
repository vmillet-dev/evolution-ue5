// Fills msgstr entries of a PO file from a JSON map { "English source": "Translation" }.
// Usage: node Tools/Localization/apply_po.js Content/Localization/Game/fr/Game.po Tools/Localization/translations_fr_v2.json
const fs = require('fs');
const [poPath, ...jsonPaths] = process.argv.slice(2);
const tr = Object.assign({}, ...jsonPaths.map(p => JSON.parse(fs.readFileSync(p, 'utf8'))));
let po = fs.readFileSync(poPath, 'utf8').replace(/\r\n/g, '\n');
let filled = 0, missing = [];
po = po.replace(/msgid "((?:[^"\\]|\\.)*)"\nmsgstr "((?:[^"\\]|\\.)*)"/g, (all, id, str) => {
  if (id === '') return all;
  const key = id.replace(/\\"/g, '"');
  const t = tr[key];
  if (t === undefined) { if (str === '') missing.push(id); return all; }
  filled++;
  return `msgid "${id}"\nmsgstr "${t.replace(/"/g, '\\"')}"`;
});
fs.writeFileSync(poPath, po);
console.log(`filled=${filled} missing=${missing.length}`); missing.forEach(m => console.log('MISSING: ' + m));
