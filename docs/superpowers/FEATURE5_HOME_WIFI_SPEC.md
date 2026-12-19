# Feature 5 — Home-Network Portal, Saved Networks & Pairing Security (spec draft, 2026-12-18)

> **Status:** implemented 2026-12-18 (6b1b488); the pairing/session part was replaced by Feature 5b (33372a8, [FEATURE5B_SEALED_PORTAL_SPEC.md](FEATURE5B_SEALED_PORTAL_SPEC.md)).

User request: "I would like not to re-join from my router to the board and back. Better: the board joins
the saved WiFi and tells me how to open its pages. A manager for multiple saved WiFi credentials, so I can
use it in different places. Some security so attackers cannot just call endpoints on the board."

Builds on Feature 4 (`src/ui/portal*.cpp`, `src/ui/scene_portal.cpp`, `src/hal/net.*`). Same rules:
AGENTS.md, docs/clean_code.md (files ≤ 450 lines, functions ≤ 60, pure C++17 + native tests for logic),
docs/originality.md.

## A. Saved networks (up to 5)

- **Pure core** `lib/pet_core/src/wifi_list.{h,cpp}` (no Arduino): `struct WifiCred { char ssid[33]; char pass[65]; }`,
  `struct WifiList { WifiCred items[kMaxWifi = 5]; uint8_t count; }` with
  - `bool upsert(ssid, pass)` — existing SSID: update password and move to front (most recent);
    new: insert at front; full: **reject** (`false`), the user forgets one first (no silent eviction).
  - `bool remove(uint8_t idx)`, `int find(const char* ssid)`.
  - `int pickBest(const ScanEntry* scan, size_t n)` — index of the saved network with the strongest RSSI
    among the scan results (ties → more recent), `-1` if none visible.
  - SSID validation: 1–32 bytes; password 0 or 8–63 bytes (WPA2 rules).
- **HAL** `src/hal/net_creds.cpp`: NVS persistence of the list (`Preferences` namespace `pebblit`, keys
  `wifiN`, `wifiS0..4`, `wifiP0..4`). **Migration:** an existing single `wifiS`/`wifiP` pair becomes slot 0
  and the old keys are removed. API: `credCount()`, `credSsid(i)`, `addCred()`, `forgetCred(i)`, `forgetAll()`.
  Passwords never leave the device (never sent to a page or printed on serial).
- **Time sync** (`syncTask`): blocking scan in the task → `pickBest` → connect to that network. None visible
  → `Failed` (toast "no saved WiFi nearby").
- **WiFi setup page** (existing AP flow) now *adds* a network to the list (keeps the others).
- **Settings row** "WiFi setup" becomes **"WiFi networks"**, value `"N saved"`; OK opens the existing setup AP
  to add one. Console: `wifi` lists SSIDs, `wifi <ssid> <pass>` adds, `wifi forget <i|all>`.

## B. Portal over the home network (station mode, the default)

- Settings → **Phone portal**:
  1. If any network is saved: net state `Idle → PortalJoin` (CAS). Non-blocking: async scan, `pickBest`,
     `WiFi.begin()`; driven from `pollAp(now)` with a 15 s deadline. On `WL_CONNECTED`: create `WebServer`
     on port 80, start mDNS `pebblit` (`http://pebblit.local`), state `PortalSta`.
  2. No saved network, none in range or join timeout → **fall back to direct mode** (today's WPA2 AP
     `Pebblit-portal`), toast "no saved WiFi here: direct mode".
- Device screen (station mode): `Phone portal`, the network name, **`http://<IP>`** (always shown;
  Android often lacks mDNS), `pebblit.local`, the **pairing code**, minutes left, `M = close`.
- Lifecycle unchanged: 5-min idle (real pages only), 15-min hard cap, M closes; close = server/mDNS stop,
  disconnect, radio fully off, `Idle`. `startSync` refuses all portal states. The radio never stays on
  outside an open portal or a sync.

## C. Security (both modes)

Threat: anyone on the same LAN (or who learns the AP PIN) calling endpoints; a malicious web page in the
user's own browser (CSRF / DNS rebinding).

- **Portal is on-demand only** (opened on the device, auto-closes). Nothing listens otherwise.
- **Pairing code:** a fresh random 6-digit code (`esp_random()` with the radio on) per portal session,
  shown only on the device screen. `GET /` without a valid session → login page (code field).
  `POST /login` with the right code → 128-bit random session token, `Set-Cookie: pbs=<32 hex>; HttpOnly;
  SameSite=Strict; Path=/`, `303 → /`. Up to 2 sessions (phone + laptop; a 3rd login drops the oldest).
- **Every** route except `GET /` (login form), `POST /login` and captive redirects requires the cookie
  (constant-time compare); otherwise `GET` → login page, `POST` → `403`.
- **Brute force:** 5 wrong codes → the code rotates (new one on screen), device toast "wrong code tried",
  and logins are refused for 30 s. 10^6 codes × rotation makes guessing impractical.
- **Host check (DNS rebinding):** authenticated routes require `Host` ∈ {current IP, `pebblit.local`,
  `192.168.4.1`}; otherwise `403`.
- **CSRF:** `SameSite=Strict` + every state-changing `POST` must carry `Origin`/`Referer` matching the
  allowed hosts when present, plus a per-session form token (hidden field) checked server-side.
- **Restore** keeps the on-device hold-OK confirm (Feature 4). WiFi add/forget from the page are
  applied directly (authenticated) but never reveal stored passwords.
- Pure, tested core: `lib/pet_core/src/portal_auth.{h,cpp}` — `PairingGuard` (code check with attempt
  counting, rotation and lockout deadline via an injected `IRng&`/time), session token table,
  `constEq()`, `hostAllowed()`. Native tests cover each rule.
- **Known limit (documented):** plain HTTP. On a shared/untrusted LAN an eavesdropper could read the
  page and the session cookie while the portal is open. Mitigated by on-demand + short lifetime +
  on-device restore confirm; MANUAL advises using it on networks you trust (or direct mode).

## D. Network manager on the phone page

- New card "WiFi networks": the saved SSIDs (escaped), a **Forget** button each (`POST /wifi/forget`, idx),
  and **Add network** (`POST /wifi/add`, ssid + password, ≤ 5). The network the board is on right now
  cannot be forgotten from the page while connected through it (avoid cutting the page off) — or allow
  it and say "applies after the portal closes". Bodies use the streamed fixed-buffer raw handler pattern.

## E. Files (expected)

- `lib/pet_core/src/wifi_list.{h,cpp}`, `lib/pet_core/src/portal_auth.{h,cpp}` + `test/test_core/test_wifi_auth.cpp`.
- `src/hal/net.cpp` (AP + STA portal link), `src/hal/net_creds.cpp` (NVS list), `src/hal/net.h`.
- `src/ui/portal.cpp` (session, auth gate), `src/ui/portal_wifi.cpp` (login + wifi routes),
  `src/ui/portal_page.cpp` (login page, wifi card), `src/ui/scene_portal.cpp` (station screen).
- Docs: MANUAL (WiFi networks, portal modes, pairing code, security note), HANDOFF, smoke_test.

---

## Review amendments (2 reviewers, both *approve-with-amendments*; these supersede A–E above)

**UX / structure**
- **One entry:** "WiFi setup" and "Phone portal" merge into Settings → **WiFi & phone** (value `N saved`).
  The separate setup AP page (`kPage`/`handleRoot`/`handleSave`, `Scene::WifiSetup`) is removed: direct mode
  (`Pebblit-portal`, `WIFI_AP_STA` + async scan) shows the WiFi card, so one visit adds a network *and* opens
  the journal. Home mode: device **L = Direct** switches to direct mode (for untrusted networks).
- On close: if a network was added or the clock is not Known / last sync > 12 h → start a time sync.
  No NTP on the loop thread while the portal is open.
- Forgetting the network the page is served over is allowed ("forgotten; the portal stays until closed").

**Net / storage**
- `WiFi.persistent(false)` in `net::begin()` (otherwise IDF stores every password in `nvs.net80211`);
  one-time `WiFi.eraseAP()` during migration of the old `wifiS`/`wifiP` keys.
- The list is one versioned NVS blob `wifiL` (pure `encodeWifiList`/`decodeWifiList`, write blob first, then
  remove old keys). Password: empty, 8–63 chars, or exactly 64 hex digits (PSK). WPA/TKIP-only routers
  are unsupported (arduino-esp32 minimum security WPA2) — documented.
- `syncTask`: blocking scan → `pickBest`; none visible → try the most recent network once (hidden SSIDs).
- **Resync back-off:** failed syncs retry at most hourly (`resyncDue(now, lastOkMs, lastTryMs)`, pure + tested).
- Portal link state machine in net (`PortalJoin → PortalSta`, or fallback `PortalJoin → PortalAp` via a
  private path — not `acquireAp`'s Idle CAS): `mode(STA)` → async scan (≤ 5 s, never `begin()` while
  scanning) → `pickBest` → `scanDelete()` → `begin()` (≤ 12 s) → mDNS `pebblit` + server. M cancels in
  any portal state. Routes are installed by a UI callback right before `server->begin()`.
- Station mode: no DNS server, no captive redirect (unknown GET → 404). Direct mode keeps the captive redirect.

**Security**
- **All non-GET requests go through one catch-all raw `RequestHandler`** (covers `/login` and unknown
  paths, so the WebServer never mallocs a client-sized body). At `RAW_START` (headers parsed): Host
  allowed, `Content-Length` ≤ cap, cookie valid (except `/login`), else `client().stop()`. Total body time
  ≤ 3 s, else `client().stop()` (no slowloris freeze of the UI loop). Multipart bodies bypass `canRaw`
  (framework `isForm`) → residual risk, documented; they are rejected at `handle()`.
- `collectHeaders({"Cookie","Origin"})` before `begin()`; Host via `hostHeader()`. Pure helpers handle
  `:80` ports, case, and cookie-token boundaries (`xpbs=`).
- Host check on **every** route (incl. `GET /`, `/login`). `Origin` checked when present. **No form token**
  (redundant with SameSite=Strict + Host + Origin).
- Pairing code rotates after every successful login and after 5 wrong tries (+30 s lockout, device toast).
  Fixed 2-slot session table, cleared on close; cookie `Max-Age=900`.
- Every response: `Cache-Control: no-store`, `X-Frame-Options: DENY`,
  `Content-Security-Policy: frame-ancestors 'none'`, `Referrer-Policy: no-referrer`.
- Secrets hygiene: body buffer zeroed after parsing and before free; the code is never logged.
- Pure core `PortalAuth` (value type, injected `IRng`): `login(code, now, rng, tokenOut) → Verdict`,
  `sessionValid(cookieHeader)`, `hostAllowed(host, ip)`, `originAllowed(origin, ip)`, `constEq`.
- MANUAL: plain HTTP — anyone who can sniff the LAN can take the session until the portal closes, and
  WPA2-PSK peers can decrypt each other; use direct mode on guest/hotel WiFi.

## Post-implementation adversarial review (fixed before commit)

Verdict *ship-after-fixes*; no auth bypass found. Fixed:
- The framework's body read restarts its 5 s timeout per byte (a dripping client could stall the loop for
  hours): the gate now waits for the whole (≤ 1400-char) body at `RAW_START` with a 1.5 s deadline, else
  drops the client. `platformio.ini` caps WebServer header/line waits (2 s / 1 s), line length (1024), URI
  (256), query args (8) and multipart arg length (256) — multipart bypasses the raw gate, so its pre-login
  heap use is now bounded too.
- Non-ASCII SSIDs: `escapeHtml` passes UTF-8 bytes through, so they can be forgotten / picked correctly.
- `stopPortal` always `scanDelete()`s (a cancel during the scan left the scanning flag set).
- A portal whose link died (fallback refused) closes itself instead of showing "looking..." for 5 min.
- The strongest saved network is chosen among *all* scan results (sync and portal), not the first 12/20.
- Migration is idempotent: old keys are removed only after the blob is written and `eraseAP()` succeeded.
- "Network added" survives the Direct switch and the leave-scene path (time sync after closing).
- Not-found responses carry the security headers; stack copies of the list are wiped.
- Accepted: an attacker on the LAN can keep the owner locked out while the portal is open (MANUAL says:
  close the portal or use Direct); `parseBody`/`urlDecode`/`escapeHtml` are not unit-tested (UI layer).
