// png.mjs — rasterises every SVG that build.mjs wrote into doc/diagrams/<lang>/, using a headless
// Edge or Chrome (the same thing that produced the PNGs already in the repository).
//
//   node doc/diagrams/build.mjs
//   node doc/diagrams/png.mjs            # every language
//   node doc/diagrams/png.mjs en         # one language
//
// Set BROWSER to the browser executable to use something else.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const dir = path.dirname(fileURLToPath(import.meta.url));

const candidates = [
  process.env.BROWSER,
  'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  'C:/Program Files (x86)/Google/Chrome/Application/chrome.exe',
  '/usr/bin/microsoft-edge', '/usr/bin/google-chrome', '/usr/bin/chromium',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
].filter(Boolean);
const browser = candidates.find((p) => fs.existsSync(p));
if (!browser) {
  console.error('no Edge or Chrome found; set BROWSER to the executable');
  process.exit(1);
}

const all = fs.readdirSync(dir).filter((n) => fs.existsSync(path.join(dir, n, 'manifest.json')));
const langs = process.argv.slice(2).length ? process.argv.slice(2) : all;
const profile = path.join(os.tmpdir(), 'u3la-diagram-shots');

for (const lang of langs) {
  const sub = path.join(dir, lang);
  const info = JSON.parse(fs.readFileSync(path.join(sub, 'manifest.json'), 'utf8'));
  for (const i of info) {
    const svg = path.join(sub, i.file);
    const png = svg.replace(/\.svg$/, '.png');
    const url = 'file:///' + svg.replace(/\\/g, '/');
    execFileSync(browser, [
      '--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1',
      '--user-data-dir=' + profile,
      `--window-size=${i.width},${i.height}`,
      '--screenshot=' + png,
      url,
    ], { stdio: 'ignore' });
    console.log(lang + '/' + i.file.replace(/\.svg$/, '.png') + '  ' + i.width + ' x ' + i.height);
  }
}