// Tests the phone-portal page script (src/ui/portal_script.cpp) with node, no DOM:
//   node firmware/tools/portal_js_test.mjs
// FIPS 180-4 / RFC 4231 vectors plus the golden sealed request/response that the C++ native test
// (test/test_core/test_seal.cpp) and the Python reference (tools/seal_ref.py) pin as well.
import { readFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const here = path.dirname(fileURLToPath(import.meta.url));
const src = readFileSync(path.join(here, '../src/ui/portal_script.cpp'), 'utf8');
const js = src.slice(src.indexOf('R"JS(') + 5, src.indexOf(')JS"'));
const ctx = { TextEncoder, TextDecoder, Uint8Array, Int32Array, Math, String };
vm.createContext(ctx);
vm.runInContext(js + '\nthis.PB = PB;', ctx);
const PB = ctx.PB;

const hex = (b) => Buffer.from(b).toString('hex');
const unhex = (s) => new Uint8Array(Buffer.from(s, 'hex'));
let failed = 0, passed = 0;
function check(name, got, want) {
  if (got === want) { passed++; return; }
  failed++;
  console.log(`FAIL ${name}\n  got  ${got}\n  want ${want}`);
}

check('sha256 empty', hex(PB.sha256(new Uint8Array(0))), 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855');
check('sha256 abc', hex(PB.sha256(PB.utf8('abc'))), 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad');
check('sha256 448', hex(PB.sha256(PB.utf8('abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq'))),
  '248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1');
check('sha256 1M a', hex(PB.sha256(new Uint8Array(1000000).fill(97))),
  'cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0');
for (let n = 50; n < 70; n++) {  // padding boundaries vs node's own SHA-256
  const m = new Uint8Array(n).fill(n);
  const { createHash } = await import('node:crypto');
  check(`sha256 len ${n}`, hex(PB.sha256(m)), createHash('sha256').update(m).digest('hex'));
}
check('hmac 4231-1', hex(PB.hmac(new Uint8Array(20).fill(0x0b), PB.utf8('Hi There'))),
  'b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7');
check('hmac 4231-2', hex(PB.hmac(PB.utf8('Jefe'), PB.utf8('what do ya want for nothing?'))),
  '5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843');
check('hmac 4231-6', hex(PB.hmac(new Uint8Array(131).fill(0xaa), PB.utf8('Test Using Larger Than Block-Size Key - Hash Key First'))),
  '60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54');

const key = PB.keyFromText('041o-61o5 0r3g-g28a');
check('key text', key && hex(key), '0102030405060708090a');
check('key short', PB.keyFromText('041061050R3GG28'), null);
check('key bad char', PB.keyFromText('041061050R3GG28U'), null);

const ref = execFileSync('python', [path.join(here, 'seal_ref.py')], { encoding: 'utf8' });
const golden = Object.fromEntries(ref.trim().split(/\r?\n/).map((l) => l.split(' ')).map((p) => [p[0], p[p.length - 1]]));
const keys = PB.derive(key);
check('encQ', hex(keys.q), golden.encQ);
const nonce = unhex('a0a1a2a3a4a5a6a7a8a9aaab');
const req = PB.seal(keys, PB.utf8('/wifi/add\nssid=Home&pass=secret+pass'), 7, nonce);
check('sealed request', hex(req.wire), golden.request);
const resp = unhex(golden.response);
const o = PB.open(keys, req, resp);
check('open status', o && o.status, 0);
check('open content', o && new TextDecoder().decode(o.content), '<p>ok</p>');
const bad = new Uint8Array(resp); bad[100] ^= 1;
check('tampered response', PB.open(keys, req, bad), null);
check('truncated response', PB.open(keys, req, resp.subarray(0, 527)), null);
check('pad bucket', PB.seal(keys, new Uint8Array(126), 1, nonce).wire.length, 17 + 128 + 16);
check('pad next bucket', PB.seal(keys, new Uint8Array(127), 1, nonce).wire.length, 17 + 256 + 16);

console.log(`${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
