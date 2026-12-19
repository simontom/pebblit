# Feature 5b — Sealed portal: no secret or data in clear on the network

Status: implemented 2026-12-18. The draft below was reviewed by two agents (security, ESP32/UX); the
**As built** section at the end supersedes it where they differ.

## Problem
Feature 5 serves the portal over plain HTTP on the user's own network. Anyone who can read that traffic
(open/café WiFi, any other client of a WPA2-PSK network that captured the handshake, a compromised router):
1. copies the `pbs` session cookie and acts as the owner until the portal closes (add/forget networks, read
   the journal, download the backup, stage a restore — restore still needs hold-OK on the device);
2. **reads the WiFi password** of every network added on the page (`/wifi/add` body is cleartext);
3. reads the journal / backup / saved network names.

Out of scope (documented): an *active* attacker who can rewrite pages in transit (ARP spoofing, evil router).
Without a certificate the browser trusts, nothing served over HTTP defeats that; Direct mode (WPA2 AP,
password only on the device screen) remains the answer for untrusted networks.

## Options considered
- **HTTPS with a self-signed certificate** (esp_https_server / mbedTLS): browser "not private" interstitial on
  every new key, ~35-45 KB heap per TLS session, rewrite of the server on esp_http_server, cert generation +
  storage; still MITM-able unless the user compares a fingerprint. Rejected for a desk toy.
- **Bigger login code only**: the session token is still a bearer token in clear. Rejected.
- **Chosen: a key that never travels on the network + sealed requests/responses** (below).

## Design
**Pairing key K**: 80 random bits per portal opening (esp_random), shown on the device:
- as a **QR code** of `http://<host>/#<K in base32>` — the URL fragment is never sent by the browser, so the
  network never sees K. Scan → page opens → done (no typing at all);
- as text `XXXX-XXXX-XXXX-XXXX` (Crockford base32, case-insensitive, dashes/spaces ignored) for typing on
  `http://<IP>` when the camera is not an option.
- Direct mode: first a WiFi-join QR (`WIFI:T:WPA;S:Pebblit-portal;P:<pin>;;`), then the URL QR once a phone
  has joined (or on a key press).
K rotates on each portal opening; it is wiped on close. No cookie, no login POST, no session slots.

**Keys**: kEnc = HMAC-SHA256(K, "pebblit enc"), kMac = HMAC-SHA256(K, "pebblit mac").

**Request** (all data and actions; `fetch` from the page script): `POST /x`, body (application/octet-stream) =
`ctr(8, big-endian) || C || tag(32)` where P = `path "\n" urlencoded-form`, C = ChaCha20(kEnc,
nonce = 0x00 || 0x00000000... || ctr (12 bytes: dir byte 0, 3 zero, ctr 8), counter 1) XOR P,
tag = HMAC-SHA256(kMac, "Q" || ctr || C). Server: Host check, size cap, read whole body with deadline,
constant-time tag check, `ctr > lastCtr` (replay), decrypt, dispatch the inner path, `lastCtr = ctr`.
ctr = max(Date.now(), lastSent + 1) on the client (two tabs stay increasing; localStorage keeps lastSent).

**Response**: `ctr(8) || C' || tag'(32)` with dir byte 1 in the nonce, tag' = HMAC(kMac, "R" || ctr || C');
streamed in chunks (ChaCha20 keystream state + incremental HMAC), tag appended at the end. The page script
verifies the tag, decrypts and places the HTML fragment in `<main>`. Backup download = decrypted Blob →
`URL.createObjectURL`; restore upload = FileReader text → sealed request.

**Wrong tags**: count toward a 5-strike limit → K is rotated on the device ("someone tried a wrong key"),
same UX as Feature 5's wrong code. (Online guessing of 80 bits is hopeless anyway; this is a DoS brake and
an alarm.)

**Unauthenticated surface**: `GET /` returns a fixed shell (HTML + ~4 KB script: SHA-256, HMAC, ChaCha20,
base32, UI glue), no data. Host allowlist stays on every route (DNS rebinding). Origin check stays on POST.
Security headers stay. All other paths: 404 (home) / captive 302 (direct).

**Crypto code**: one C++ implementation of SHA-256, HMAC-SHA256 and ChaCha20 in `pet_core` (pure, native
tests against FIPS 180-4 / RFC 4231 / RFC 8439 vectors) — no mbedTLS dependency so native tests cover the
exact code that runs. The JS twin is tested with node against the same vectors and against C++ outputs.

**QR**: vendored Nayuki `qrcodegen` (MIT, C) in `firmware/lib/qrcodegen`, byte mode, ECC M, version ≤ 4,
drawn at 3 px/module (29-33 modules → ≤ 99 px + quiet zone on the 160×128 panel).

**Test plan**: native vectors (C++), node vectors (JS), on-board: unit gate, drive.py screenshots of the
QR decoded on the PC (opencv / zxing), a Python client that speaks the sealed protocol to the real board
(replay rejected, wrong tag rejected + rotation, Host/Origin, sizes), and the real page in a browser.

## Open questions for review
1. Is ChaCha20 + HMAC-SHA256 encrypt-then-MAC with these nonces sound? Any nonce reuse risk (client clock
   going backwards across reloads, two tabs, the device rebooting with the same K — K is fresh per opening)?
2. Is 80 bits enough for K given ≤ 15 min lifetime and offline brute force from captured tags?
3. Should GET / stay unauthenticated (shell only)? Anything an attacker gains from it?
4. Simpler alternative with the same guarantees we missed?
5. ESP32 feasibility: heap/stack for the crypto, QR at 3 px on a 1.8" TN panel, script size in flash.

## Review outcome (both reviewers: adopt with changes) and as built
- **Nonces:** random 12 bytes per request (`crypto.getRandomValues`, available on plain HTTP; `crypto.subtle`
  is not). Separate keys per direction (`enc-q`, `enc-r`, `mac` = HMAC(K, "pebblit/v1/...")); the reply uses
  the request nonce under `enc-r`. `ctr` is only the replay guard (strictly increasing per key), with a 409
  carrying the last value so racing tabs resync. No client clock, no localStorage.
- **One primitive:** ChaCha20 dropped; the keystream is HMAC-SHA256 in counter mode. Tags are 16 bytes;
  the reply tag binds the request tag. Plaintext padded to 128 (requests) / 512 (replies) byte buckets;
  the status lives inside the sealed reply. Exact wire format: top of `lib/pet_core/src/seal.h`.
- **No lockout lever:** the 5-strikes rotation was dropped (anyone could lock the owner out). Wrong key →
  401, counted, device toast "wrong key (old tab?)" at most every 30 s. Malformed → 400, not counted.
- **Surface:** `GET /` = data-free shell (CSP: `default-src 'none'`, script and style pinned by SHA-256,
  `form-action 'none'`); every data request is `POST /x`. Shell fields have no `name` and are disabled
  until the script runs. Fragment read then `history.replaceState`; key kept in sessionStorage only.
  Server-side HTML escaping stays (neighbours' SSIDs are attacker-controlled); `<progress>` replaces
  inline styles so the CSP needs no `unsafe-inline`.
- **QR:** the IP only (no pebblit.local), version 3, ECC M, 3 px modules, 2-module quiet zone; encoder =
  the ricmoo QRCode copy shipped inside LovyanGFX (no new dependency). Direct mode: WiFi-join QR first,
  page QR once a phone joined (or RIGHT).

## Post-implementation reviews (fixed before commit)
- **Framework WebServer replaced** by our own minimal server (`ui/portal_http.cpp` + pure
  `pet_core/http_head.*`): the framework reads whole multipart bodies before any handler runs (no total
  size or time bound). Now: one request per connection, head ≤ 1536 bytes within 1 s, POST /x only with
  `application/octet-stream` and a size in the sealed range, body within 0.5 s, everything else refused
  before any body byte is read; no Transfer-Encoding.
- Page script: replies for a replaced key are ignored and the newer request queued (QR scan while a
  request is out); `hashchange` adopts a newly scanned key in an open tab; bad `%` fragments no longer
  stop the script; oversized inputs refused client-side; status 2 shows a note instead of a blank page.
- The QR text/bitmap (holding the key) is wiped when the portal closes.
- Accepted residual risks: an active attacker who can modify traffic can replace the shell (out of scope:
  Direct mode); a LAN peer can slow the single-threaded portal while it is open (each connection is cut
  after ~1.5 s); shoulder surfing of the screen.

## Verification (2026-12-18)
- Native: SHA-256 (FIPS 180-4), HMAC (RFC 4231), golden request/response shared by C++, the page script
  (node) and an independent Python implementation (`tools/seal_ref.py`); head parser; edge cases.
- On the ESP32: all unit suites (`pio test -e ttgo`), `tools/portal_client.py` (35 checks against the
  live board), `tools/qr_check.py` (all three on-screen QR codes decode with valid BCH + Reed-Solomon),
  and the real page in a desktop browser (QR-link flow, reload, key change, add/forget network).
- Page glue (`tools/portal_page_test.mjs`, fake DOM + a simulated board written from the spec): typed
  key (case, spaces, dashes, O/0), QR fragment, reload, wrong key, 409 resync, damaged reply, closed
  portal, status 2, oversize, sealed form fields, backup download, key change mid-request, render error;
  plus the typed key against the live board. It found that notes wiped the journal page (fixed: notes
  now sit above the page).
- Opening the portal while the display slept (console `portal open`) left the screen dark and the
  first press only woke it; the portal scene now wakes the display (the QR must show).
- Phone-camera scanning verified by the user 2026-12-19. Not verified: scanning on the TN panel at an angle; the captive sign-in sheets of
  iOS/Android in Direct mode (smoke test 46-50).
