'use strict';
// core/test/session/gen-stateline.js — what lib/stateline.js answers, for core/session/stateline.cpp to match:
//   node core/test/session/gen-stateline.js   ->  core/test/fixtures/session/stateline.json
// Regenerate whenever lib/stateline.js changes; core/test/session/build.ps1 stateline compares.
const fs = require('fs');
const path = require('path');
const ROOT = path.join(__dirname, '..', '..', '..');
const { stateLine, sections, plain } = require(path.join(ROOT, 'lib', 'stateline.js'));

const texts = [
  // the house format, as sessions end their answers
  'Body text.\n\n✅ **DONE:** both products are on the form\n⏸ **WAITING:** the signed A8 letter\n**DECIDE:** Are the bait stations only outside, or inside too?',
  '✅ **DONE:** Weigh request sent.\n⏸ **WAITING:** Their weights. Once they reply, I\'ll redo the math.\n**DECIDE:** Nothing right now.',
  '⏸ **WAITING:** the production deploy to finish. **DECIDE:** nothing.',
  '👉 **DECIDE:** pick one',
  '👉️ **DECIDE:**\n\n- the first option\n- the second',
  '**DECIDE:** None', '**DECIDE:** n/a', '**DECIDE:** N/A, all settled', '**DECIDE:** Nonexistent tables: drop them?', '**DECIDE:** no decision needed',
  'DONE: x\nDECIDE:\n\n\n  which one?\n---\nmore', 'DECIDE: first\n\nDECIDE: second', 'DECIDE: first\n\nDECIDE:   \n', 'UNDONE: not a label? DONE:yes',
  'WAITING: the [PR #12](https://github.com/x/y/pull/12) to merge `main`', 'WAITING: __bold__ and **bold** and `code`',
  '**WAITING** : spaced out', '✅️ DONE: shipped — WAITING: Drew', 'WAITING:\n---\nafter a rule',
  // no house format: the last paragraph
  'Checking the sheets.', 'First paragraph.\n\nSecond paragraph, the conclusion.', 'Line one\nline two\n\n\n\n',
  '- a list item\n- another\n  - nested\n1. numbered\n2) also numbered\n> quoted\n• bullet', '* star bullet\n*not a bullet*', '- \n- x', '-  \n  - y', '- - x',
  'Shipped it 🚀 and the tests pass 😀', 'x'.repeat(198) + '🚀🚀🚀', 'y'.repeat(250), 'z'.repeat(200), 'é'.repeat(201),
  'tabs\tand nbsp em space', 'crlf\r\n\r\nsecond\r\npara', 'a b\n\n- c', '[unclosed link](', '[a](b)[c](d) [e] (f)', '', '   \n\n  ', null,
  'Done ✓ 日本語',
];
const recaps = [null, '', 'You were working on the export. (disable recaps in /config)', '  The deploy is waiting on CI. (DISABLE RECAPS IN /CONFIG) twice (disable recaps in /config)', '**recap** with `code`'];

const cases = [];
for (const t of texts) cases.push({ lastText: t, recap: null, out: stateLine(t, null) });
for (const r of recaps) for (const t of ['Just a paragraph.', null, 'WAITING: CI', '**DECIDE:** nothing.']) cases.push({ lastText: t, recap: r, out: stateLine(t, r) });
const plains = texts.filter(t => t != null).map(t => ({ in: t, out: plain(t) }));
const secs = texts.filter(t => t != null).map(t => ({ in: t, out: sections(t) }));

const f = path.join(ROOT, 'core', 'test', 'fixtures', 'session', 'stateline.json');
fs.writeFileSync(f, JSON.stringify({ cases, plain: plains, sections: secs }, null, 1) + '\n');
console.log(`wrote stateline -> ${path.relative(process.cwd(), f)} (${cases.length} cases)`);
