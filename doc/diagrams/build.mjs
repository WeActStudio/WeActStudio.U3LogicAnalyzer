// build.mjs — draws every acquisition diagram and writes the HTML page, once per language.
//
//   node doc/diagrams/build.mjs
//
// Output goes to doc/diagrams/<lang>/: <name>.svg per diagram, manifest.json, acquisition-sequence.html.
// specs.<lang>.mjs holds the diagram content, text.<lang>.mjs the page around the diagrams.
// PNGs for the Markdown pages are made from the SVGs by png.mjs (needs Edge or Chrome).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { renderSequence } from './seq.mjs';
import * as zhCN from './specs.zh_CN.mjs';
import * as en from './specs.en.mjs';
import { page as zhCNPage } from './text.zh_CN.mjs';
import { page as enPage } from './text.en.mjs';

const dir = path.dirname(fileURLToPath(import.meta.url));

const langs = [
  { code: 'zh_CN', diagrams: zhCN.diagrams, library: zhCN.library, page: zhCNPage },
  { code: 'en', diagrams: en.diagrams, library: en.library, page: enPage },
];

for (const lang of langs) {
  const out = path.join(dir, lang.code);
  fs.mkdirSync(out, { recursive: true });
  const info = [];
  for (const d of lang.diagrams) {
    const { svg, width, height } = renderSequence({ ...d, library: lang.library });
    fs.writeFileSync(path.join(out, d.file + '.svg'), svg, 'utf8');
    info.push({ id: d.id, file: d.file + '.svg', width, height, title: d.title });
    console.log(lang.code + '/' + d.file + '.svg  ' + width + ' x ' + height);
  }
  fs.writeFileSync(path.join(out, 'manifest.json'), JSON.stringify(info, null, 2), 'utf8');
  const html = lang.page(info);
  fs.writeFileSync(path.join(out, 'acquisition-sequence.html'), html, 'utf8');
  console.log(lang.code + '/acquisition-sequence.html  ' + html.length + ' chars');
}