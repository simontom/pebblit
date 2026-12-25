// Tests the phone-portal page glue (src/ui/portal_script.cpp) in node with a small fake DOM:
//   node firmware/tools/portal_page_test.mjs                       (against a simulated board)
//   node firmware/tools/portal_page_test.mjs http://<IP>/#<KEY>    (+ the typed-key flow on the real board)
// Covers what the crypto vectors in portal_js_test.mjs do not: typing the key, the QR fragment, error
// paths (wrong key, replay resync, damaged reply, closed portal, oversize, status 2), key changes while
// a request is out, and that a thrown render does not leave the page stuck.
import { readFileSync } from 'node:fs';
import vm from 'node:vm';
import { webcrypto } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const here = path.dirname(fileURLToPath(import.meta.url));
const src = readFileSync(path.join(here, '../src/ui/portal_script.cpp'), 'utf8');
const SCRIPT = src.slice(src.indexOf('R"JS(') + 5, src.indexOf(')JS"'));
const enc = new TextEncoder();
const dec = new TextDecoder();
const BASE = { TextEncoder, TextDecoder, Uint8Array, Int32Array, Math, String, Error, Promise, parseInt,
  decodeURIComponent, Symbol, Array, Object, JSON };

// PB alone (no DOM) for the simulated board's side of the protocol.
const pbCtx = vm.createContext({ ...BASE });
vm.runInContext(SCRIPT + '\nthis.PB = PB;', pbCtx);
const PB = pbCtx.PB;
const cat = (...a) => { const r = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let o = 0; for (const x of a) { r.set(x, o); o += x.length; } return r; };
const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

// The board's half of seal.h, written from the spec (independent of the C++ and of PB.open/PB.seal).
class SimBoard {
  constructor(keyText) { this.keys = PB.derive(PB.keyFromText(keyText)); this.lastCtr = 0; this.log = []; this.override = null; }
  reply(status, content, nonce, reqTag) {
    const total = Math.ceil((1 + content.length + 4) / 512) * 512;
    const p = new Uint8Array(total); p[0] = status; p.set(content, 1);
    const n = content.length; p.set([n >>> 24 & 255, n >>> 16 & 255, n >>> 8 & 255, n & 255], total - 4);
    const c = PB.ks(this.keys.r, nonce, p);
    return { status: 200, body: cat(c, PB.hmac(this.keys.m, cat(enc.encode('R'), reqTag, c)).subarray(0, 16)) };
  }
  handle(wire) {
    const head = wire.subarray(0, 17), c = wire.subarray(17, wire.length - 16), tag = wire.subarray(wire.length - 16);
    if (wire[0] !== 1 || c.length % 128) return { status: 400, body: enc.encode('bad request') };
    if (!eq(PB.hmac(this.keys.m, cat(enc.encode('Q'), head, c)).subarray(0, 16), tag)) return { status: 401, body: enc.encode('key') };
    const ctr = (wire[13] << 24 | wire[14] << 16 | wire[15] << 8 | wire[16]) >>> 0;
    if (ctr <= this.lastCtr) return { status: 409, body: enc.encode(String(this.lastCtr)) };
    this.lastCtr = ctr;
    const nonce = wire.slice(1, 13), p = PB.ks(this.keys.q, nonce, new Uint8Array(c));
    const inner = dec.decode(p.subarray(2, 2 + (p[0] << 8 | p[1])));
    this.log.push(inner);
    const path = inner.split('\n')[0];
    if (this.override) { const o = this.override(inner, nonce, tag); if (o) return o; }
    if (path === '/page') return this.reply(0, enc.encode('<h2>WiFi networks</h2>'), nonce, tag);
    if (path === '/backup') return this.reply(1, enc.encode('PBLT-backup'), nonce, tag);
    if (path === '/wifi/add') return this.reply(0, enc.encode('<p>Saved.</p>' + inner), nonce, tag);
    return this.reply(2, new Uint8Array(0), nonce, tag);
  }
}

// A fake page holding the shell's elements; m.innerHTML = template (key card) recreates kt / kb / msg.
function makePage({ hash = '', storage = {}, fetchImpl }) {
  const els = {}, docListeners = {}, winListeners = {}, clicks = [], replaced = [], focused = [];
  const mk = (id) => ({ id, value: '', disabled: true, textContent: '', className: '', attrs: {}, children: [],
    appendChild(ch) { this.children.push(ch); }, getAttribute(n) { return n in this.attrs ? this.attrs[n] : null; },
    closest(sel) { return sel.slice(1, -1) in this.attrs ? this : null; }, hasAttribute(n) { return n in this.attrs; },
    focus() { focused.push(this.id); }, click() { clicks.push(this); }, remove() {} });
  const keyCard = () => { els.msg = mk('msg'); els.kt = mk('kt'); els.kb = mk('kb'); };
  let html = 'KEYCARD', throwOnce = false;
  const renders = [];
  els.m = { id: 'm', children: [],
    get innerHTML() { return html; },
    set innerHTML(v) { if (throwOnce) { throwOnce = false; throw new Error('render'); } html = v; renders.push(v);
      delete els.note; this.children = [];
      for (const id of ['scan', 'ws', 'wp', 'ps', 'nm']) { if (v.includes(`id=${id}`)) els[id] = mk(id); else delete els[id]; }
      if (v === 'KEYCARD') keyCard(); else { delete els.msg; delete els.kt; delete els.kb; } },
    insertBefore(ch) { this.children.unshift(ch); if (ch.id) els[ch.id] = ch; } };
  els.kt0 = { id: 'kt0', innerHTML: 'KEYCARD' };
  keyCard();
  const store = { ...storage };
  const ss = { getItem: (k) => (k in store ? store[k] : null), setItem: (k, v) => { store[k] = String(v); }, removeItem: (k) => { delete store[k]; } };
  const location = { hash };
  class FormData { constructor(f) { this.f = f; } [Symbol.iterator]() { return this.f.fields[Symbol.iterator](); } }
  const ctx = vm.createContext({ ...BASE, setTimeout, clearTimeout, URLSearchParams, FormData, Blob,
    crypto: webcrypto, location, fetch: fetchImpl,
    URL: { createObjectURL: () => 'blob:x', revokeObjectURL: () => {} },
    history: { replaceState: (a, b, url) => { replaced.push(url); location.hash = ''; } },
    window: { sessionStorage: ss, addEventListener: (t, f) => { winListeners[t] = f; } },
    document: { getElementById: (id) => els[id] || null, get activeElement() { return els[page.active] || null; }, addEventListener: (t, f) => { docListeners[t] = f; },
      createElement: (tag) => mk(tag), body: { appendChild() {} } } });
  const page = {
    active: '', els, store, clicks, replaced, location, renders,
    msg: () => (els.msg || els.note || { textContent: '' }).textContent,
    html: () => els.m.innerHTML,
    type(text) { els.kt.value = text; docListeners.submit({ preventDefault() {}, target: { id: 'kf' } }); },
    submit(x, fields) { docListeners.submit({ preventDefault() {}, target: { id: '', attrs: { 'data-x': x }, fields,
      getAttribute: (n) => (n === 'data-x' ? x : null) } }); },
    clickGet(p) { const b = mk('b'); b.attrs['data-get'] = p; docListeners.click({ preventDefault() {}, target: b }); },
    scan(h) { location.hash = '#' + h; winListeners.hashchange(); },
    failNextRender() { throwOnce = true; },
    renderFailed: () => !throwOnce,
    pick(ssid, open) { const b = mk('b'); b.attrs['data-pick'] = ssid; if (open) b.attrs['data-open'] = '';
      docListeners.click({ preventDefault() {}, target: b }); },
    tick(id, checked) { els[id].checked = checked; docListeners.change({ target: els[id] }); },
    press(attr) { let kept = false; const b = mk('b'); if (attr) b.attrs[attr] = '';
      docListeners.mousedown({ preventDefault() { kept = true; }, target: b }); return kept; },
    focused,
  };
  vm.runInContext(SCRIPT, ctx);
  return page;
}

function simFetch(board, { delayMs = 0, down = false, mangle = false } = {}) {
  const calls = [];
  const fn = (url, opts) => {
    calls.push(url);
    if (down) return Promise.reject(new TypeError('Failed to fetch'));
    const r = board.handle(new Uint8Array(opts.body));
    if (mangle && r.status === 200) r.body[3] ^= 1;
    const res = { status: r.status, text: () => Promise.resolve(dec.decode(r.body)),
      arrayBuffer: () => Promise.resolve(r.body.buffer.slice(r.body.byteOffset, r.body.byteOffset + r.body.length)) };
    const held = fn.hold;  // a promise: this answer stays out until it resolves
    return settle(delayMs).then(() => held).then(() => res);
  };
  fn.calls = calls;
  fn.hold = null;
  return fn;
}

const settle = (ms) => new Promise((r) => setTimeout(r, ms));
// Waits for an outcome, however slow the PC is; on a timeout the check that follows fails.
async function until(ok, maxMs = 10000) {
  for (const end = Date.now() + maxMs; !ok() && Date.now() < end;) await settle(5);
}
function latch() {
  let open;
  const held = new Promise((r) => { open = r; });
  return { held, open };
}
// A case that throws (say, the page never rendered) is one FAIL; the others still run.
async function run(name, body) {
  try { await body(); } catch (e) { check(`${name}: ${e}`, false); }
}
const journal = (p) => p.html().includes('WiFi networks');
let passed = 0, failed = 0;
function check(name, ok, detail) {
  if (ok) { passed++; return; }
  failed++;
  console.log(`FAIL ${name}${detail === undefined ? '' : '\n  ' + JSON.stringify(detail)}`);
}

const KEY = '6RX7BQHRR4FHB0ZN', KEY2 = 'AMJP4KKM6023RQ8N';

// 1. Typed key: lower case, spaces and dashes, O for 0 -> journal; key kept per tab.
await run('typed key', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ fetchImpl: f });
  check('fresh shell asks for the key', p.els.kt && !p.els.kt.disabled && f.calls.length === 0);
  p.type('6rx7-bqhr r4fh-boz n');
  await until(() => journal(p));
  check('typed key opens the journal', p.html().includes('WiFi networks'), p.html());
  check('typed key kept for reloads', p.store.pbk === '6rx7-bqhr r4fh-boz n');
  check('only POST /x is used', f.calls.every((u) => u === '/x'), f.calls);
});
// 2. Malformed key: no request at all.
await run('malformed key', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ fetchImpl: f });
  p.type('6RX7-BQHR');
  await until(() => p.msg().includes('16 letters'));
  check('short key refused locally', p.msg().includes('16 letters') && f.calls.length === 0, p.msg());
});
// 3. Well-formed but wrong key: 401 -> key card again with a message, stored key dropped.
await run('wrong key', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ fetchImpl: f });
  p.type(KEY2);
  await until(() => p.msg().includes('does not match'));
  check('wrong key -> asks again', p.els.kt && p.msg().includes('does not match'), p.msg());
  check('wrong key forgotten', !('pbk' in p.store));
});
// 4. QR fragment: key used, removed from the address bar; a bad % escape does not stop the script.
await run('QR fragment', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ hash: '#' + KEY, fetchImpl: f });
  await until(() => journal(p));
  check('QR fragment opens the journal', p.html().includes('WiFi networks'));
  check('fragment stripped from the URL', p.replaced[0] === '/' && p.location.hash === '');
  const q = makePage({ hash: '#%E0%A4', fetchImpl: simFetch(board) });
  await until(() => q.els.kt && !q.els.kt.disabled);
  check('bad fragment still shows the key card', q.els.kt && !q.els.kt.disabled);
});
// 5. Reload: the stored key is used without asking.
await run('reload', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ storage: { pbk: KEY, pbc: '5' }, fetchImpl: f });
  await until(() => journal(p));
  check('reload stays paired', p.html().includes('WiFi networks'));
});
// 6. Replay guard: a stale counter (another tab went ahead) resyncs once and succeeds.
await run('replay guard', async () => {
  const board = new SimBoard(KEY); board.lastCtr = 900;
  const f = simFetch(board);
  const p = makePage({ storage: { pbk: KEY, pbc: '3' }, fetchImpl: f });
  await until(() => journal(p));
  await settle(50);  // an extra request would show up by now
  check('409 resync then success', p.html().includes('WiFi networks') && f.calls.length === 2, f.calls.length);
  check('counter moved past the board', Number(p.store.pbc) > 900, p.store.pbc);
});
// 7. Damaged reply, closed portal, status 2, oversize.
await run('error replies', async () => {
  const board = new SimBoard(KEY);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: simFetch(board, { mangle: true }) });
  await until(() => p.msg().includes('damaged'));
  check('damaged reply reported', p.msg().includes('damaged'), p.msg());
  const q = makePage({ storage: { pbk: KEY }, fetchImpl: simFetch(board, { down: true }) });
  await until(() => q.msg().includes('closed the portal'));
  check('closed portal reported', q.msg().includes('closed the portal'), q.msg());
  const ok = simFetch(board);
  const r = makePage({ storage: { pbk: KEY }, fetchImpl: ok });
  await until(() => journal(r));
  r.clickGet('/nope');
  await until(() => r.msg().includes('could not do that'));
  check('status 2 keeps the page', r.html().includes('WiFi networks') && r.msg().includes('could not do that'), r.msg());
  const n = ok.calls.length;
  r.submit('/restore', [['hex', 'ab'.repeat(800)], ['confirm', 'yes']]);
  await until(() => r.msg().includes('too large'));
  check('oversize refused before sending', ok.calls.length === n && r.msg().includes('too large'), r.msg());
});
// 8. Forms and the backup button go out sealed with their fields; the backup becomes a download.
await run('forms and backup', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => journal(p));
  p.submit('/wifi/add', [['ssid', 'Café Net'], ['pass', 'a&b=c d']]);
  await until(() => board.log.some((x) => x.startsWith('/wifi/add')));
  check('form fields sealed and decoded on the board', board.log.includes('/wifi/add\nssid=Caf%C3%A9+Net&pass=a%26b%3Dc+d'), board.log);
  p.clickGet('/backup');
  await until(() => p.clicks.length > 0);
  await settle(50);  // a second one would show up by now
  check('backup triggers a download', p.clicks.length === 1, p.clicks.length);
});
// 9. A new QR scanned while a request is out: the old answer is ignored, the new key wins.
await run('key change', async () => {
  const board = new SimBoard(KEY2), f = simFetch(board, { delayMs: 40 });
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });  // old tab: last opening's key
  await until(() => f.calls.length === 1);
  p.scan(KEY2);
  await until(() => journal(p));
  check('new key adopted mid-request', p.html().includes('WiFi networks'), p.html());
  check('new key stored', p.store.pbk === KEY2);
});
// 9b. The same, but the old key's answer is valid and late: it must never be shown.
await run('late answer for the old key', async () => {
  const oldBoard = new SimBoard(KEY), fOld = simFetch(oldBoard), fNew = simFetch(new SimBoard(KEY2));
  oldBoard.override = (inner, nonce, tag) => oldBoard.reply(0, enc.encode('OLD PAGE'), nonce, tag);
  const late = latch();
  fOld.hold = late.held;
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: (...a) => (fOld.calls.length ? fNew : fOld)(...a) });
  await until(() => fOld.calls.length === 1);
  p.scan(KEY2);
  late.open();
  await until(() => journal(p));
  check('new key page shown after the late answer', journal(p) && fNew.calls.length === 1, p.html());
  check('late answer for the old key never shown', !p.renders.includes('OLD PAGE'), p.renders);
});
// 10. A render that throws does not leave the page stuck "busy".
await run('render error', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => journal(p));
  p.failNextRender();
  p.clickGet('/page');
  await until(() => p.renderFailed());
  const n = f.calls.length;
  p.clickGet('/page');
  await until(() => f.calls.length > n);
  await settle(50);
  check('page not stuck after a render error', f.calls.length === n + 1, [n, f.calls.length]);
});

// 11. Network list: tapping a row fills the name, clears + focuses the password; an open network says so.
// Show password shows and hides what is typed; another network hides it again.
await run('network list', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  board.override = (inner, nonce, tag) => (inner.startsWith('/page')
    ? board.reply(0, enc.encode('<input id=ws><input id=wp><input id=ps>'), nonce, tag) : null);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => p.els.wp);
  p.els.wp.value = 'old';
  p.pick('Caf\u00e9 "5G"', false);
  check('pick fills the name', p.els.ws.value === 'Caf\u00e9 "5G"' && p.els.wp.value === '' && p.focused.at(-1) === 'wp');
  p.pick('Free', true);
  check('pick of an open network hints no password', /open network/.test(p.els.wp.placeholder), p.els.wp.placeholder);
  p.els.wp.value = 'hunter22';
  p.tick('ps', true);
  check('Show password shows it', p.els.wp.type === 'text' && p.els.wp.value === 'hunter22', p.els.wp.type);
  p.tick('ps', false);
  check('unticked hides it again', p.els.wp.type === 'password' && p.els.wp.value === 'hunter22', p.els.wp.type);
  p.tick('ps', true);
  p.pick('Other', false);
  check('another network hides the password', p.els.wp.type === 'password' && p.els.ps.checked === false);
  check('pick and Show password send nothing', f.calls.length === 1, f.calls.length);
  const focusesAfterTick = () => { const n = p.focused.length; p.tick('ps', true); return p.focused.slice(n).join(); };
  p.active = 'wp';
  check('a tap on the box while typing keeps the keyboard', p.press('data-keep') && focusesAfterTick() === 'wp');
  p.active = '';
  check('otherwise the focus is left alone', !p.press('data-keep') && focusesAfterTick() === '');
});
// 11a. The network form: the real markup, and what a redraw keeps or clears.
await run('network form', async () => {
  const cpp = readFileSync(path.join(here, '../src/ui/portal_page.cpp'), 'utf8').replace(/\r\n/g, '\n');
  const form = cpp.slice(cpp.indexOf('kWifiAdd[] PROGMEM = R"HTML(') + 28).split(')HTML"')[0];
  const tag = (id) => form.match(new RegExp(`<input[^>]*\\bid=${id}\\b[^>]*>`))?.[0] || '';
  check('Show password is a checkbox that is never sent', /type=checkbox/.test(tag('ps')) && !/name=/.test(tag('ps')), tag('ps'));
  check('password starts hidden', /type=password/.test(tag('wp')) && /name=pass/.test(tag('wp')), tag('wp'));
  for (const a of ['autocapitalize=off', 'autocorrect=off', 'spellcheck=false']) check(`password has ${a}`, tag('wp').includes(a), tag('wp'));
  check('short passwords stop at the form', /minlength=8/.test(tag('wp')), tag('wp'));
  const board = new SimBoard(KEY), f = simFetch(board);
  board.override = (inner, nonce, t) => board.reply(0, enc.encode(form), nonce, t);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => p.els.ps);
  p.els.ws.value = 'Home'; p.els.wp.value = 'hunter22'; p.active = 'wp';
  p.tick('ps', true);
  p.clickGet('/wifi/scan');
  await until(() => p.renders.length === 2);
  check('a redraw keeps the network being typed', p.els.ws.value === 'Home' && p.els.wp.value === 'hunter22'
    && p.els.wp.type === 'text' && p.els.ps.checked && p.focused.at(-1) === 'wp', p.els.wp);
  p.submit('/wifi/add', [['ssid', 'Home'], ['pass', 'hunter22']]);
  check('saving hides the password at once', p.els.wp.type === 'password' && !p.els.ps.checked);
  await until(() => p.renders.length === 3);
  check('fields are empty after saving', p.els.ws.value === '' && p.els.wp.value === '' && !p.els.ps.checked);
});
// 11b. Naming: the form goes out sealed; what is typed (and the focus) survives a redraw; no field, no trouble.
await run('name form', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  let named = false;
  board.override = (inner, nonce, tag) => {
    if (inner.startsWith('/name')) named = true;
    return board.reply(0, enc.encode(named ? '<p>Name saved.</p>' : '<input id=nm>'), nonce, tag);
  };
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => p.els.nm);
  const before = p.els.nm;
  before.value = 'Moss';
  p.active = 'nm';
  p.submit('/wifi/forget', [['ssid', 'Old']]);
  await until(() => p.renders.length === 2);
  check('typed name survives a redraw', p.els.nm !== before && p.els.nm.value === 'Moss', p.els.nm.value);
  check('focus returns to the name field', p.focused.at(-1) === 'nm', p.focused);
  p.submit('/name', [['name', 'Moss Bay']]);
  await until(() => p.renders.length === 3);
  check('name sent sealed', board.log.at(-1) === '/name\nname=Moss+Bay', board.log);
  check('page without a name field shown', p.html().includes('Name saved') && !p.els.nm, p.html());
});
// 12. While the board searches (#scan) the page asks again, stops once the list is there, and never
// reloads over a half-typed form.
const scanPolling = run('scan polling', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  let scans = 2;
  board.override = (inner, nonce, tag) => (inner.startsWith('/page')
    ? board.reply(0, enc.encode(scans-- > 0 ? '<p id=scan>Looking</p><input id=ws><input id=wp>' : '<h2>WiFi networks</h2>'), nonce, tag)
    : null);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => journal(p), 20000);
  await settle(3000);  // longer than one poll: it has stopped asking
  check('scan polled until the list is there', f.calls.length === 3 && p.html().includes('WiFi networks'), f.calls.length);
  scans = 5;
  const q = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => q.els.ws);
  const n = f.calls.length;
  q.els.ws.value = 'typing';
  await settle(3000);
  check('no reload over a half-typed form', f.calls.length === n, [n, f.calls.length]);
});
// 12a. A name being typed also holds the poll back; an empty name field does not.
const nameDuringPoll = run('name typed during a scan', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  board.override = (inner, nonce, tag) => (inner.startsWith('/page')
    ? board.reply(0, enc.encode('<p id=scan>Looking</p><input id=nm>'), nonce, tag) : null);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => p.renders.length >= 2, 20000);
  check('an empty name field does not stop the poll', p.renders.length >= 2, p.renders.length);
  p.els.nm.value = 'MOS';
  const n = f.calls.length;
  await settle(3000);
  check('no reload over a half-typed name', f.calls.length === n, [n, f.calls.length]);
});
// 12b. A tap made while a slow poll is out is sent once the poll has been answered.
const tapDuringPoll = run('tap during a poll', async () => {
  const board = new SimBoard(KEY), f = simFetch(board, { delayMs: 1500 });
  board.override = (inner, nonce, tag) => (inner.startsWith('/page')
    ? board.reply(0, enc.encode('<p id=scan>Looking</p><input id=ws><input id=wp>'), nonce, tag) : null);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => f.calls.length >= 2, 20000);  // the first poll is out and takes 1.5 s
  p.submit('/wifi/forget', [['ssid', 'Old']]);
  await until(() => board.log.some((x) => x.startsWith('/wifi/forget')), 20000);
  check('tap during a poll still reaches the board', board.log.includes('/wifi/forget\nssid=Old'), board.log);
});
// 12c. A tap waiting behind another request is not replaced when the poll timer fires meanwhile.
const tapBeforePoll = run('tap waiting when a poll is due', async () => {
  const board = new SimBoard(KEY), f = simFetch(board);
  board.override = (inner, nonce, tag) => (inner.startsWith('/page')
    ? board.reply(0, enc.encode('<p id=scan>Looking</p><input id=ws><input id=wp>'), nonce, tag) : null);
  const p = makePage({ storage: { pbk: KEY }, fetchImpl: f });
  await until(() => p.els.scan);  // from here the poll timer runs
  const slow = latch();
  f.hold = slow.held;
  p.clickGet('/nope');
  p.submit('/wifi/forget', [['ssid', 'Old']]);
  await settle(3000);  // longer than the poll timer
  check('nothing sent while a request is out', f.calls.length === 2, board.log);
  f.hold = null;
  slow.open();
  await until(() => f.calls.length > 2);
  check('waiting tap sent next, not a poll', board.log[2] === '/wifi/forget\nssid=Old', board.log);
});
await Promise.all([scanPolling, nameDuringPoll, tapDuringPoll, tapBeforePoll]);  // the slow ones share the wait

// 13. Optional: the real board, with the key typed by hand (lower case, grouped).
const live = process.argv[2];
if (live) {
  const m = live.match(/^(http:\/\/[^/]+)\/#(.+)$/);
  const realFetch = (url, opts) => fetch(m[1] + url, opts);
  const p = makePage({ fetchImpl: realFetch });
  const typed = m[2].toLowerCase().match(/.{4}/g).join(' ');
  p.type(typed);
  await until(() => journal(p));
  check('live board: typed key opens the journal', p.html().includes('WiFi networks'), p.html().slice(0, 120));
  const q = makePage({ fetchImpl: realFetch });
  q.type('0000 0000 0000 0000');
  await until(() => q.msg().includes('does not match'));
  check('live board: wrong typed key refused', q.msg().includes('does not match'), q.msg());
}

console.log(`${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
