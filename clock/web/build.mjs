// Makes index.html, the page inside the clock, from page.html and the link code it shares with the app.
// node web/build.mjs          writes it     node web/build.mjs --check   only says whether it is up to date
import { readFileSync, writeFileSync } from 'node:fs'; import { createRequire } from 'node:module'; import { fileURLToPath } from 'node:url';
const here = f => fileURLToPath(new URL(f, import.meta.url)), app = process.env.APP_DIR || here('../../app'), { build } = createRequire(app + '/package.json')('esbuild');
const r = await build({ entryPoints: [app + '/src/link.ts'], bundle: true, minify: true, format: 'iife', globalName: 'ClockLink', target: 'es2020', write: false, legalComments: 'none', absWorkingDir: app });
const out = readFileSync(here('page.html'), 'utf8').replace('/*LINK*/', () => r.outputFiles[0].text.trim().replace(/<\/script/g, '<\\/script'));
if (process.argv.includes('--check')) { if (readFileSync(here('index.html'), 'utf8') !== out) { console.error('web/index.html is out of date. Run: node web/build.mjs'); process.exit(1); } } else { writeFileSync(here('index.html'), out); console.log('index.html', out.length, 'bytes'); }
