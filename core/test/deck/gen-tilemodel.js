'use strict';
// Generate core/test/fixtures/deck/tilemodel.json from the REAL lib/tilemodel.js (required as it is).
//   node core/test/deck/gen-tilemodel.js
// The pure rules (cleanModel / cleanEffort, plan, step, checkRequest, ID_RE, launchArgs) on synthetic values; the
// C++ test (tilemodel_test.cpp) compares core/deck/tilemodel.cpp to every row. `now` is pinned.
const fs = require('fs');
const path = require('path');
const T = require(path.join(__dirname, '..', '..', '..', 'lib', 'tilemodel.js'));

const NOW = Date.parse('2026-11-24T17:00:00.000Z');
const TILE = '0f3c9a52-1111-4222-8333-444455556666';
const values = ['opus', 'Sonnet', ' haiku ', 'FABLE', 'claude-opus-5-5', 'claude-sonnet-5-5', 'claude-haiku-5-5', 'claude-fable-5-2', 'default', 'account', 'none', 'clear', 'account-default', '', 'gpt-4', 'claude-opus-4-8', null,
  'low', 'MEDIUM', 'high', 'xhigh', 'max', 'ultra', 'x'];
const out = { now: NOW, models: T.MODELS, efforts: T.EFFORTS, model: [], effort: [], plan: [], step: [], requests: [], ids: [] };
for (const v of values) { out.model.push({ v, out: T.cleanModel(v) === undefined ? 'unknown' : T.cleanModel(v) }); out.effort.push({ v, out: T.cleanEffort(v) === undefined ? 'unknown' : T.cleanEffort(v) }); }
const curs = [{}, { model: 'claude-opus-5-5', effort: 'high' }, { model: 'claude-sonnet-5-5' }, { effort: 'low' }];
const changes = [{ model: 'sonnet', effort: 'medium' }, { effort: 'low' }, { model: null }, { effort: null }, { default: true }, { model: 'nope' }, { effort: 'nope' }, { model: 'sonnet' }, {}, { default: true, model: 'haiku' }, { model: 'default', effort: 'default' }];
for (const cur of curs) for (const change of changes) out.plan.push({ cur, change, out: T.plan(cur, change) });
const v = o => ({ id: 'a', kind: 'claude', asleep: false, running: true, ready: true, background: 0, talking: false, lastKeyAt: 0, ...o });
const views = [
  [['a'], [v({ ready: false })]], [['a'], [v({})]], [['a'], [v({ background: 2 })]], [['a'], [v({ talking: true })]], [['a'], [v({ lastKeyAt: NOW - 5000 })]], [['a'], [v({ lastKeyAt: NOW - 31000 })]],
  [['a', 'g', 's', 'x'], [v({ asleep: true }), v({ id: 's', kind: 'shell' }), v({ id: 'x', running: false, ready: false })]], [[], [v({})]], [['a', 'b'], [v({}), v({ id: 'b', ready: false })]],
];
for (const [pending, vs] of views) out.step.push({ pending, views: vs, now: NOW, out: T.step(pending, vs, NOW) });
const rid = n => `tm-20261124T1200${String(n).padStart(2, '0')}Z-abcd`;
const raw = o => ({ v: 1, kind: 'tile-model', id: rid(1), tile: TILE, model: 'sonnet', effort: 'medium', ...o });
const reqs = [
  [raw({}), rid(1)], [raw({ model: undefined, effort: undefined, default: true }), rid(1)], [raw({}), rid(2)], [raw({ kind: 'x' }), rid(1)], [raw({ tile: '' }), rid(1)], [raw({ tile: 'zz' }), rid(1)],
  [raw({ model: undefined, effort: undefined }), rid(1)], [raw({ model: 'gpt' }), rid(1)], [raw({ effort: 'ultra' }), rid(1)], [raw({ expiresAt: '2000-01-01T00:00:00.000Z' }), rid(1)], [raw({ expiresAt: '2099-01-01T00:00:00.000Z' }), rid(1)],
  [raw({ model: 'default', effort: undefined, by: '  session:x   y ' }), rid(1)], [raw({ model: null, effort: 'low' }), rid(1)], [raw({ tile: TILE.toUpperCase() }), rid(1)], [null, rid(1)], [[], rid(1)], [raw({ id: 'tm-bad' }), 'tm-bad'],
];
for (const [r, id] of reqs) out.requests.push({ raw: r === undefined ? null : JSON.parse(JSON.stringify(r)), id, now: NOW, out: T.checkRequest(r, id, NOW) });
for (const id of [rid(1), 'tm-20261124T120000Z-ABCD', 'tm-20261124t120000z-abcd', 'tm-20261124T120000Z-abcg', 'tm-2026112T120000Z-abcd', 'x', '']) out.ids.push({ id, ok: T.ID_RE.test(id) });
fs.writeFileSync(path.join(__dirname, '..', 'fixtures', 'deck', 'tilemodel.json'), JSON.stringify(out, null, 1));
console.log('tilemodel.json:', out.model.length + out.effort.length, 'values,', out.plan.length, 'plans,', out.step.length, 'steps,', out.requests.length, 'requests');
