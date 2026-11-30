'use strict';
// Generate core/test/fixtures/deck/diverge.json from the REAL lib/diverge.js (required as it is).
//   node core/test/deck/gen-diverge.js
// userswitch's DIVERGED refusal text, pairs of session files compared by their entry uuids (the files' text is
// recorded: the C++ test loads it into fake::MemFiles), backup names for pinned instants, size and last-active
// words, and the strip's data. The compare runs on a temp folder (fs.mkdtempSync under os.tmpdir(), removed after);
// no path is part of an answer. No local-time value is used: every word is UTC.
const fs = require('fs');
const os = require('os');
const path = require('path');
const D = require(path.join(__dirname, '..', '..', '..', 'lib', 'diverge.js'));

const SID = '0d1e7e00-5e55-4000-8000-00000000d1ee';
const line = (u, ts, extra) => JSON.stringify({ parentUuid: null, uuid: u, timestamp: ts, type: 'user', message: { content: extra || 'hi "uuid":"nope"' } });
const out = { sid: SID, refusals: [], compares: [], stamps: [], sizes: [], lasts: [], strips: [] };

// ---- the refusal text
const real = `userswitch: ${SID} already exists under claudets and has DIVERGED from the source.\r\n  target last active: 2026-11-23T17:46:12Z  (has messages the source does not)\r\n  source last active: 2026-11-27T20:06:25Z\r\n  The target may hold newer or forked work, so it is NOT overwritten.\r\n`;
for (const text of [real, '\x1b[31m' + real + '\x1b[0m', real.replace(/\r/g, ''), `userswitch: no transcript found for session ${SID} under any ~/.claude* account\r\n`, '',
  'userswitch: x already exists under ts and has DIVERGED', `userswitch: ${SID} already exists under ts and has DIVERGED from the source.\r\n  target last active: unknown\r\n  source last active: 2026-11-27T20:06:25Z\r\n`,
  `\x1b]0;title\x07${real}`]) out.refusals.push({ text, diverged: D.refusedAsDiverged(text), lasts: D.refusalLasts(text) });

// ---- two copies
const sh = ['s1', 's2', 's3'].map((u, i) => line(u, `2026-11-20T10:0${i}:00.000Z`));
const cases = [
  { name: 'diverged', src: [...sh, line('a1', '2026-11-27T20:01:00.000Z'), line('a2', '2026-11-27T20:06:25.765Z')], tgt: [...sh, line('t1', '2026-11-23T17:46:12.000Z')] },
  { name: 'target a subset', src: [...sh, line('a1', '2026-11-27T20:01:00.000Z')], tgt: sh.slice(0, 2) },
  { name: 'identical', src: sh, tgt: sh },
  { name: 'nothing shared', src: [line('a1', '2026-01-01T00:00:00Z')], tgt: [line('t1', '2026-01-02T00:00:00Z')] },
  { name: 'duplicate ids count once', src: [...sh, sh[0], sh[1]], tgt: [sh[0], line('t1', '2026-11-23T17:46:12.000Z'), line('t1', '2026-11-23T17:46:13.000Z')] },
  { name: 'no timestamps', src: ['{"uuid":"x1"}', '{"uuid":"x2"}'], tgt: ['{"uuid":"x1"}'] },
  { name: 'big id counts', src: Array.from({ length: 300 }, (_, i) => line('u' + i, '2026-11-20T10:00:00.000Z')), tgt: Array.from({ length: 200 }, (_, i) => line('u' + (i + 150), '2026-11-21T10:00:00.000Z')) },
];
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'gen-diverge-'));
try {
  cases.forEach((c, i) => {
    const mk = (a, lines) => { const d = path.join(root, `${i}-${a}`, 'projects', 'C--x'); fs.mkdirSync(d, { recursive: true }); const f = path.join(d, `${SID}.jsonl`); fs.writeFileSync(f, lines.join('\n') + '\n'); return f; };
    const sf = mk('s', c.src), tf = mk('t', c.tgt);
    const got = D.compare(sf, tf);
    const strip = side => ({ size: side.size, last: side.last, only: side.only });
    out.compares.push({ name: c.name, srcText: c.src.join('\n') + '\n', tgtText: c.tgt.join('\n') + '\n', out: { source: strip(got.source), target: strip(got.target), shared: got.shared } });
    const lasts = { source: '2026-11-27T20:06:25Z', target: '2026-11-23T17:46:12Z' };
    const view = D.stripView({ sid: SID, source: { id: 'claudev', label: 'vv' }, target: { id: 'claudets', label: 'ts' }, cmp: got, lasts });
    out.strips.push({ name: c.name, cmp: { source: strip(got.source), target: strip(got.target), shared: got.shared }, lasts, out: view });
  });
  // unreadable copy: only the refusal's own stamps are known
  const lasts = { source: '2026-11-27T20:06:25Z', target: null };
  out.strips.push({ name: 'no copy readable', cmp: null, lasts, out: D.stripView({ sid: SID, source: { id: 'claudev', label: '' }, target: { id: 'claudets', label: 'ts' }, cmp: null, lasts }) });
} finally { fs.rmSync(root, { recursive: true, force: true }); }

// ---- backup names, sizes, words
for (const iso of ['2026-11-27T20:10:53.000Z', '2026-01-01T00:00:00.000Z', '2026-12-31T23:59:59.999Z', '2028-02-29T12:00:00.000Z', '2027-03-01T05:06:07.000Z']) {
  const ms = Date.parse(iso);
  out.stamps.push({ ms, stamp: D.stamp(new Date(ms)), name: D.backupName('C:\\a\\b\\' + SID + '.jsonl', new Date(ms)) });
}
for (const n of [0, 1, 500, 1023, 1024, 1536, 2048, 1048575, 1048576, 3 * 1048576, 10485759, 10485760, 52428800, 1073741823, 1073741824, 5 * 1073741824, 4128, 123456789]) out.sizes.push({ n, out: D.sizeWords(n) });
for (const v of [null, '', 'yesterday', '2026-11-23T17:46:12.000Z', '2026-11-23T17:46:12Z', '2026-11-23T17:46Z', '2026-11-23T17:46:12.5Z', '2026-11-23T17:46:12+02:00', '2026-11-23 17:46:12', '2026-11-23T17:46:12.Z', 17]) out.lasts.push({ v, out: D.lastWords(v) });

fs.writeFileSync(path.join(__dirname, '..', 'fixtures', 'deck', 'diverge.json'), JSON.stringify(out, null, 1) + '\n');
console.log(`diverge.json: ${out.refusals.length} refusals, ${out.compares.length} compares, ${out.stamps.length} stamps, ${out.sizes.length} sizes, ${out.lasts.length} words, ${out.strips.length} strips`);
