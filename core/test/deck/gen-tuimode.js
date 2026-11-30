'use strict';
// Generate core/test/fixtures/deck/tuimode.json from the REAL lib/tuimode.js (required as it is).
//   node core/test/deck/gen-tuimode.js
// settings.json texts and whether each asks for the fullscreen renderer; the C++ test (tuimode_test.cpp) compares
// core/deck/rules.cpp tuiFullscreen to every row, and the variable's name to ENV.
const fs = require('fs');
const path = require('path');
const T = require(path.join(__dirname, '..', '..', '..', 'lib', 'tuimode.js'));

const texts = [
  '{"tui":"fullscreen"}',
  '{\n  "model": "opus",\n  "tui": "fullscreen",\n  "hooks": {}\n}',
  '﻿{"tui":"fullscreen"}',
  '{"tui":"default"}', '{"tui":"classic"}', '{"tui":"Fullscreen"}', '{"tui":" fullscreen"}', '{"tui":true}', '{"tui":null}', '{"tui":["fullscreen"]}',
  '{"model":"opus"}', '{}', '[]', '["fullscreen"]', 'null', '"fullscreen"', '42',
  '{"tui":"fullscreen"', '{"tui":"fullscreen",}', '', ' ', '﻿',
  '{"env":{"tui":"fullscreen"}}', '{"tui":"default","tui":"fullscreen"}',
];
const out = { env: T.ENV, rows: texts.map(text => ({ text, fullscreen: T.tuiFullscreen(text) })) };
fs.writeFileSync(path.join(__dirname, '..', 'fixtures', 'deck', 'tuimode.json'), JSON.stringify(out, null, 1));
console.log(`tuimode.json: ${out.rows.length} rows`);
