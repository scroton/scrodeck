'use strict';
// Generate core/test/fixtures/deck/pause.json from the REAL lib/pause.js (required as it is).
//   node core/test/deck/gen-pause.js
// The four reasons' PAUSE and RESUME texts (2026-12-01), and scripted runs of the Pauses state machine - the reasons
// kept and changed, Resume on a tile that is not paused, a queued Resume dropped by another prompt or a /clear, marks
// read back - each op followed by every tile's view / saved / kind. The C++ test (pause_test.cpp) replays the ops on
// core/deck/pause.hpp and compares every row; it reads "the Claude Deck" in a text as its own DECK_EDITION_THE.
const fs = require('fs');
const path = require('path');
const P = require(path.join(__dirname, '..', '..', '..', 'lib', 'pause.js'));

const T0 = Date.parse('2026-12-01T14:00:00.000Z');
const S = 1000;
const out = { kinds: P.KINDS, prompts: {}, clean: [], runs: [] };
for (const k of P.KINDS) out.prompts[k] = { pause: P.PAUSE_PROMPTS[k], resume: P.RESUME_PROMPTS[k] };
for (const k of ['deck', 'pc', 'account', 'wifi', '', 'PC', 'nonsense']) out.clean.push({ k, out: P.cleanKind(k) });

// a view as main.js builds it (lib/pause.js step)
const V = (id, o = {}) => ({ id, running: true, ready: true, status: 'idle', statusAt: T0 - S, lastText: 'All done.', lastAssistantAt: T0 - 2 * S, prompt: null, sid: 's-' + id, ...o });

function run(name, ids, ops) {
  const ps = new P.Pauses();
  const rows = [];
  for (const op of ops) {
    let res = null;
    if (op.op === 'pause') ps.pause(op.id, op.now, { untilRestart: !!op.untilRestart, textBefore: op.textBefore == null ? null : op.textBefore, file: op.file, sid: op.sid, kind: op.kind });
    else if (op.op === 'resume') res = ps.resume(op.id, { kind: op.kind || null, now: op.now, file: op.file, sid: op.sid });
    else if (op.op === 'load') ps.load(op.id, op.saved, { resumeAll: !!op.resumeAll });
    else if (op.op === 'step') { const r = ps.step(op.views, op.now, () => op.settled !== false); res = { resume: r.resume, changed: r.changed, seen: r.seen, cleared: r.cleared }; }
    const tiles = {};
    for (const id of ids) tiles[id] = { view: ps.view(id), saved: ps.saved(id), kind: ps.kindOf(id), canResume: ps.canResume(id), talking: ps.talking(id) };
    rows.push({ op, res, tiles });
  }
  out.runs.push({ name, ids, rows });
}

// the reasons kept, and changed by Resume
run('kinds', ['a', 'b', 'c'], [
  { op: 'pause', id: 'a', now: T0, kind: 'wifi', file: '/s/pause/s-a.md', sid: 's-a', textBefore: 'All done.' },
  { op: 'pause', id: 'b', now: T0, kind: 'deck', file: '/s/pause/s-b.md', sid: 's-b', textBefore: 'All done.' },
  { op: 'pause', id: 'c', now: T0, kind: 'pc', untilRestart: true, file: '/s/pause/s-c.md', sid: 's-c', textBefore: null },
  { op: 'step', now: T0 + 10 * S, views: ['a', 'b', 'c'].map(id => V(id, { statusAt: T0 + 9 * S, lastText: `Wrote it.\nPAUSED ${id} - f`, lastAssistantAt: T0 + 8 * S, prompt: { kind: 'pause', at: T0 + S } })) },
  { op: 'resume', id: 'a', now: T0 + 20 * S },
  { op: 'resume', id: 'b', kind: 'pc', now: T0 + 20 * S },
  { op: 'step', now: T0 + 21 * S, views: ['a', 'b', 'c'].map(id => V(id, { statusAt: T0 + 9 * S, lastText: `Wrote it.\nPAUSED ${id} - f`, lastAssistantAt: T0 + 8 * S, prompt: { kind: 'pause', at: T0 + S } })) },
  { op: 'resume', id: 'a', kind: 'deck', now: T0 + 22 * S },
  { op: 'step', now: T0 + 60 * S, views: ['a', 'b', 'c'].map(id => V(id, { statusAt: T0 + 59 * S, lastText: `RESUMED ${id}`, lastAssistantAt: T0 + 58 * S, prompt: { kind: 'resume', at: T0 + 22 * S } })) },
]);
// Resume on a tile that is not paused: queued, never into a running turn, typed once, then plain
run('not paused', ['x', 'y', 'z'], [
  { op: 'resume', id: 'x', kind: 'account', now: T0, file: '/s/pause/s-x.md', sid: 's-x' },
  { op: 'resume', id: 'y', now: T0, file: '/s/pause/s-y.md', sid: 's-y' },
  { op: 'resume', id: 'z', kind: 'bogus', now: T0, file: '/s/pause/s-z.md', sid: 's-z' },
  { op: 'step', now: T0 + 2 * S, views: [V('x', { status: 'busy', ready: false, statusAt: T0 + S, prompt: { kind: 'other', at: T0 - 60 * S } }), V('y', { ready: false, status: 'starting' }), V('z', { prompt: { kind: 'other', at: T0 + S } })] },
  { op: 'step', now: T0 + 10 * S, views: [V('x', { statusAt: T0 + 9 * S, lastText: 'Done.', lastAssistantAt: T0 + 8 * S, prompt: { kind: 'other', at: T0 - 60 * S } }), V('y', { sid: 's-y2' })], settled: true },
  { op: 'resume', id: 'x', kind: 'wifi', now: T0 + 11 * S },
  { op: 'step', now: T0 + 30 * S, views: [V('x', { statusAt: T0 + 29 * S, lastText: 'RESUMED x (not paused)', lastAssistantAt: T0 + 28 * S, prompt: { kind: 'resume', at: T0 + 10 * S } })] },
  { op: 'resume', id: 'x', now: T0 + 31 * S, file: '/s/pause/s-x.md', sid: 's-x' },
  { op: 'step', now: T0 + 32 * S, views: [V('x', { prompt: { kind: 'resume', at: T0 + 10 * S } })], settled: false },
]);
// marks read back at a start: the reason and a Resume picked on a tile not paused come back; old or unknown = deck
run('load', ['a', 'b', 'c', 'd'], [
  { op: 'load', id: 'a', saved: { state: 'paused', at: T0, untilRestart: false, want: false, file: '/s/pause/s-a.md', sid: 's-a', kind: 'wifi' }, resumeAll: false },
  { op: 'load', id: 'b', saved: { state: 'paused', at: T0, untilRestart: false, want: true, file: '/s/pause/s-b.md', by: 'resume', sid: 's-b', kind: 'account' }, resumeAll: false },
  { op: 'load', id: 'c', saved: { state: 'pausing', at: T0, untilRestart: true, want: false, kind: 'pc' }, resumeAll: false },
  { op: 'load', id: 'd', saved: { state: 'paused', at: T0, untilRestart: false, want: false, by: 'prompt', sid: 's-d', kind: 'nope' }, resumeAll: true },
  { op: 'step', now: T0 + 60 * S, views: ['a', 'b', 'c', 'd'].map(id => V(id, { statusAt: T0 + 59 * S, lastAssistantAt: T0 - 2 * S })), settled: true },
]);

const file = path.join(__dirname, '..', 'fixtures', 'deck', 'pause.json');
fs.writeFileSync(file, JSON.stringify(out, null, 1) + '\n');
console.log('pause.json:', P.KINDS.length, 'reasons,', out.runs.reduce((n, r) => n + r.rows.length, 0), 'ops in', out.runs.length, 'runs');
