# Feature 6 — Firmware updates over WiFi (OTA), safe and easy

Status: **draft, not reviewed, not implemented** (2026-12-20). Before building, give it the same
independent reviews as Feature 5b (security, ESP32/UX) and add an **As built** section that supersedes
this draft where they differ.

## Problem
Today the only way to update Pebblit is USB + PlatformIO (`pio run -t upload`). The flash has a single
3 MB app slot (`huge_app.csv`, "no OTA"), so there is nowhere to write a new image while the current one
runs. Updating should be possible from the phone that already talks to the device (the sealed portal), and
from the desk without a cable, **without ever risking the pet**.

## Goals
1. **A failed or interrupted update never bricks the board** and never loses the pet. The worst case
   is "still on the old version", and at most the last ~2 minutes of play are lost.
2. **Only someone at the device can install**: the pairing key comes from the screen, and the install is
   confirmed with Hold OK on the device. Nothing installs over the network alone.
3. **Easy**: pick a file on the phone page (or run one command on the PC), watch a progress bar, hold OK.
   The device then says plainly whether the update worked.
4. One protocol for phone and PC, the existing sealed portal. No second listener.

## Non-goals
- The device fetching updates from the internet itself (TLS, CA bundle, update server). Possible later on
  top of the same install path; not needed for a desk toy updated by its owner.
- Secure boot, flash encryption, eFuse anti-rollback. **Never enable these on this board**: they burn
  eFuses irreversibly, and a mistake makes USB recovery impossible.
- ArduinoOTA / espota. It runs a second always-on listener with weak MD5 auth, bypasses the sealed
  portal and the device-side confirm. Rejected.
- Downgrades over the air (see the schema rule below). Downgrades stay a USB job.

## Facts this design rests on (checked 2026-12-20)
- `firmware.bin` = 1,319,344 bytes. The stock `min_spiffs.csv` gives two app slots of 0x1E0000 =
  1,966,080 bytes: **67 % used, ~632 KB headroom**. The stock `default.csv` slots (1.25 MB) are already too
  small.
- `min_spiffs.csv` keeps `nvs` at 0x9000 / 0x5000 and `otadata` at 0xE000, exactly as `huge_app.csv`, so
  **saves, WiFi list and calibration survive the partition switch**. Nothing in the firmware uses
  SPIFFS/LittleFS/FFat, so shrinking `spiffs` from 896 KB to 128 KB costs nothing.
- The Arduino-ESP32 4.0.0 prebuilt config (`framework-arduinoespressif32-esp32-libs/sdkconfig`) has
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` and `CONFIG_APP_ROLLBACK_ENABLE=y`. The bootloader boots
  the previous slot when a new image is reset before it was marked valid. The core
  (`cores/esp32/esp32-hal-misc.c`) has weak `verifyRollbackLater()` (default false = mark valid at once)
  and `verifyOta()` hooks. `CONFIG_ESP_TASK_WDT_PANIC=y`.
- **The rollback can kill the pet.** `pet::decodeSave` rejects `schema > kSaveSchema`. `save::load` then
  returns `Corrupt` (one copy kept in NVS key `corrupt`), and `main.cpp` hatches a fresh egg that
  overwrites `petA`/`petB`. So a new firmware that migrates the save to a newer schema and then crashes
  would roll back to an old firmware that erases the pet. Deliberate downgrades have the same effect.
- The portal server accepts one sealed `POST /x` per connection, body ≤ `kMaxSealed` (~1.5 KB, inner
  ≤ 1400 bytes), whole body within `kBodyMs`. The portal closes after 5 idle minutes, 15 min hard cap.
- NVS writers today: `save.cpp` (`petA`/`petB`, `corrupt`, `past`, reset removes), `net_creds.cpp`
  (`wifiL`, removes `wifiS`/`wifiP` on migration), `imu.cpp` (`imucal`), `main.cpp` (`clk/e`, u32 every
  10 min).

## Design

### 0. Partition switch (one time, over USB)
- `platformio.ini`: `board_build.partitions = min_spiffs.csv` (update the comment: "2 x 1.875 MB app slots
  (OTA), NVS stays at 0x9000"). PlatformIO's own size check then fails the build if the app outgrows a slot.
- The partition table cannot be changed over the air. The **first OTA-capable firmware is flashed by USB**,
  after a `.pblt` backup from the portal (belt and braces: NVS does not move).
- `pack_fw.py` (below) warns when the image passes 90 % of a slot.

### 1. Version stamp
- `firmware/tools/version.py` (PlatformIO pre-script) defines `PEBBLIT_FW_VERSION` = `YYYY.MM.DD-<short
  hash>[-dirty]` from git (fallback `dev`). It is a label only: **no decision compares versions**. The
  save schema decides (below), so no semver ordering is needed.
- Shown on the Status/Settings screen, in the console `ver` command and on the portal page.

### 2. Update package `.pblfw`
`firmware/tools/pack_fw.py` (PlatformIO post-action on `firmware.bin`) writes
`pebblit-<version>.pblfw` = 64-byte header + the unchanged `firmware.bin`:

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | magic `PBLTFW1\0` |
| 8 | 1 | header version = 1 |
| 9 | 1 | flags (bit 0 reserved: signature trailer, phase 3; must be 0 now) |
| 10 | 2 | `kSaveSchema` of the image (big-endian) |
| 12 | 4 | image length (big-endian), 1 … slot size |
| 16 | 16 | version string, NUL-padded, printable ASCII |
| 32 | 32 | SHA-256 of the image |

The device validates the header **before writing anything**:
- the magic and header version are right and the flags are 0;
- the length fits the inactive slot;
- the version string is printable;
- **schema ≥ the running `kSaveSchema`**. Otherwise refuse: "older firmware would erase your Pebblit, use
  USB". Reinstalling the same version is allowed.

The header parser, the schema rule and a golden header are pure code in `pet_core` (`fw_pack.*`),
shared with `pack_fw.py` and the page script through the same vectors as the seal.

### 3. Transfer: sealed chunks through the existing portal
New inner paths, each one sealed request (counter = order and replay protection, as for every request):
- `/fw/begin\n` + 64-byte header. The device checks the header and that ≥ 4 min of portal time are left
  (else "reopen the portal and try again"), then `esp_ota_begin(next slot, OTA_WITH_SEQUENTIAL_WRITES)`.
  Use **sequential-write mode**, which erases sector by sector as data arrives. A full up-front erase would
  block the loop for seconds. The reply carries the chunk size and `have = 0`.
- `/fw/chunk\n` + be32 offset + ≤ 4096 raw bytes (one flash sector). The offset decides what happens:
  - offset == `have`: write it, update the running SHA-256, reply `have`;
  - offset < `have`: a resend after a lost reply. Reply `have` without writing;
  - offset > `have`: error, reply `have`.

  The client always continues from the `have` it gets back. Inner 4110 bytes → sealed 4257 bytes:
  add a `kMaxSealedFw` accepted **only** for `/fw/chunk` (head parsed first, as now). The static body
  buffer grows by ~2.8 KB. 1.32 MB = 323 chunks.
- `/fw/end\n`: the device compares the SHA-256 with the header, then calls `esp_ota_end`. That runs IDF's
  own image check (chip, segments, checksum, appended SHA-256). The upload becomes **staged**: the boot
  partition is *not* switched yet. Reply ok. The page says "Now hold OK on Pebblit".
- `/fw/abort\n`, a portal close, an idle timeout or M on the device → `esp_ota_abort`. The half-written
  slot is harmless: otadata still points at the running image.
- Every authentic chunk calls `touch()` (idle timer). No sync can start while the portal is open (already true).
- Bodies are ordinary sealed requests (encrypted too). Firmware is not secret, but one protocol beats a
  MAC-only variant with its own twin tests. **Measure** device-side time for 323 chunks, and revisit only if
  decryption dominates.
- The HAL uses `esp_ota_*` directly, not Arduino `Update`: `Update.end()` switches the boot partition
  immediately, and the device-side confirm needs that step held back.

### 4. Install: Hold OK on the device
While staged, the portal scene shows "Install `<version>`?" with "hold OK to install" (soft keys
No / Hold OK / No, the restore pattern). On Hold OK:
1. `save::store()` (still the old firmware and old schema);
2. write the NVS record **`otaFrom`** (namespace `pebblit`): `{rec ver u8 = 1, from version char[16],
   from schema u16, had pet u8}`. The layout is fixed forever: every future firmware reads it;
3. `esp_ota_set_boot_partition(next)`, show "Restarting…", `esp_restart()`.

No → `esp_ota_abort`, "nothing was installed".

### 5. Boot: confirm or revert (in every OTA-capable firmware)
`hal/ota.cpp` defines a strong `verifyRollbackLater()` returning **true**, so the core never auto-confirms.
At boot it reads `esp_ota_get_state_partition(running)`:
- **Not `PENDING_VERIFY`** (USB-flashed or already confirmed): normal boot. If
  `esp_ota_get_last_invalid_partition()` is set and `otaFrom` exists, the update was rolled back: toast
  "update didn't take, still on `<version>`", log the reason in `past`, erase `otaFrom`.
- **`PENDING_VERIFY`**:
  - **Persistence gate closed**: `ota::persistAllowed()` is false, and `save::store`, `save::appendPast`,
    the save reset, `net` cred writes and IMU calibration writes skip their NVS write (the state stays in
    RAM; the app keeps `dirty` set). `clk/e` (a fixed u32) may still be written. This is what keeps the old
    firmware able to read the pet after a rollback.
  - `save::load` returning **Corrupt**, or **Empty while `otaFrom.hadPet`**: roll back at once
    (`esp_ota_mark_app_invalid_rollback_and_reboot`). **Never hatch an egg** in this state.
  - `enableLoopWDT()`, so a hung loop resets, and a reset before confirmation means rollback.
  - **Confirm** when all hold: setup finished, the save check passed, the display is up, and ≥ 45 s of
    loop without a reset. Then `esp_ota_mark_app_valid_cancel_rollback()`, open the persistence gate,
    store the save at once (the migration to the new schema happens here, not earlier), toast "updated to
    `<version>`", erase `otaFrom`, disable the loop WDT.
  - **Deadline**: not confirmed after 120 s → `esp_restart()` → rollback.
  - The screen shows a small "checking update 0:38" in the status strip, so nobody unplugs it in that
    window. Unplugging anyway just rolls back (toast: "update rolled back: restarted before it was
    checked").

The decision itself is a pure function in `pet_core` (`ota_policy.*`), taking `{image state, load
result, otaFrom present / hadPet, setup done, uptime ms}` and returning `None / Wait / Confirm /
Rollback`. It has a native table test. The HAL only carries the decision out.

### 6. Front ends
- **Phone (portal page)**: a "Firmware" card showing the running version. A file input
  (`accept=".pblfw"`) parses the header in the page and shows "Install `<version>`? (`<size>` KB)". It
  sends the chunks one after another, with a `<progress>` (no inline styles, CSP unchanged in kind).
  Lost replies resume from `have`. A closed portal or a refused downgrade gets a clear note. At the end the
  page says "hold OK on Pebblit". The device shows the same progress (percentage + bar) on the portal scene.
  The page script twin (`portal_script.cpp`) grows, so regenerate its CSP hash.
- **PC**: `firmware/tools/ota_push.py <URL#key> <file.pblfw|firmware.bin>` reuses `portal_client.py`'s
  seal code (packs a `.bin` itself), prints progress and then "hold OK on the device". Optional
  `[env:ttgo-ota]` with `upload_protocol = custom` calling it, with the URL taken from
  `PEBBLIT_PORTAL_URL` (console `portal` prints it). Hold OK is still required: physical presence is
  the point.

### 7. Code placement (module boundaries per docs/clean_code.md)
- `lib/pet_core/src/fw_pack.*`: header codec + checks, chunk sequencer (`have` logic, running SHA-256),
  `otaFrom` record codec. `ota_policy.*`: boot decision. Pure C++17, native tests.
- `src/hal/ota.{h,cpp}`: `esp_ota_*` wrapper (begin/write/end/abort/stage/install), boot-time state,
  `verifyRollbackLater()`, persistence gate, loop WDT.
- `src/ui/portal_fw.cpp`: the `/fw/*` routes (keeps `portal_routes.cpp` small). The staged-install
  prompt goes in `scene_portal.cpp`; the "checking update" strip and toasts in the chrome/app.
- `hal/save.cpp`, `net_creds.cpp`, `imu.cpp`: one `if (!ota::persistAllowed()) return …;` each.
- Docs: MANUAL (how to update), HANDOFF (partition row, files table, console `ver`), hw_findings
  (partition note), smoke_test (rows below).

## Threats and residual risks
- A LAN attacker without the key: every `/fw/*` request is sealed, so they get 401 like any other route.
  Even with the key, the install needs Hold OK on the device.
- A paired user installing a hostile or foreign image: the header and IDF checks only catch accidents
  (wrong file, truncation). A foreign Arduino sketch boots and auto-confirms itself (the core default).
  Recovery is USB. Fixing this needs signatures (phase 3).
- A new firmware that boots and confirms but breaks WiFi/the portal: no further OTA until a USB flash.
  The confirm criteria cannot cover the portal without a network. Accepted.
- Power loss: during the transfer nothing changes. During the confirm window → rollback with the pet intact
  (the gate). After confirmation → normal.
- Rule for all future NVS formats (`wifiL`, `imucal`, `otaFrom`, saves): append-only, or protected by
  the persistence gate. Never rewrite a key in a form the previous firmware cannot read before
  confirmation.

## Phases
0. Partition switch + version stamp + version on screen (USB flash). Back up the pet first.
1. Device update path end to end: `fw_pack`/`ota_policy` + native tests, `hal/ota`, `/fw/*` routes,
   staged install with Hold OK, confirm-or-revert boot, persistence gate, `pack_fw.py`, `ota_push.py`.
   **The boot side must ship in the same firmware as the receive side**: every image installable over the
   air must carry the confirm logic.
2. Phone page card.
3. (Optional, only if builds are ever shared) signature trailer: ECDSA P-256 over header + image via
   mbedtls in the HAL, public key compiled in, private key only on the PC, flags bit 0. Losing the key
   only means "USB again".

## Verification
- **Native**: header vectors (good, bad magic/version/flags, oversize, unprintable version, older schema
  refused, same schema allowed); sequencer (in order, resend below `have`, gap above `have`, final length,
  SHA mismatch); `otaFrom` codec; full `ota_policy` table (Corrupt / Empty+hadPet → Rollback, confirm
  timing, deadline).
- **Shared vectors**: the golden header from `pack_fw.py` = C++ = page script (`portal_js_test.mjs`).
- **Page glue** (`portal_page_test.mjs`): upload flow on the fake board, including a lost reply + resume,
  a refused downgrade, the portal closing mid-upload, and a key change mid-upload.
- **On the board** (new smoke-test rows, each ending with `stat` showing the same pet):

| # | Do | Expect |
|---|---|---|
| O1 | Happy path from the phone | Progress on page + device, hold OK, restart, "checking update", then "updated to …", new version on Status |
| O2 | Same with `ota_push.py` | Same |
| O3 | Install a build with `-DOTA_TEST_CRASH` (panics in setup) | Boots old version, toast "update didn't take", pet intact |
| O4 | Install a build with `-DOTA_TEST_HANG` (loop stops) | Loop WDT → rollback, pet intact |
| O5 | Install a build with `-DOTA_TEST_SCHEMA_BUMP` (schema +1) **and** `OTA_TEST_CRASH` after 20 s | Rollback; the old firmware loads the pet (proves the gate: no new-schema save was written) |
| O6 | Pull USB at ~50 % of the upload | Old version boots, pet intact; a new upload works |
| O7 | Pull USB during "checking update" | Rollback toast, pet intact |
| O8 | Upload a `.pblfw` with a valid header around a random/truncated image | `esp_ota_end` refuses, nothing staged |
| O9 | Upload a package with an older schema | Refused before any write, clear message |
| O10 | Press No at the install prompt / let the portal time out while staged | "nothing was installed", still the old version |

## Open questions for review
1. Chunk size 4096 (one sector) versus RAM and the 0.5 s body deadline on slow phones: measure both.
2. Confirm after 45 s, deadline 120 s: long enough to catch early crashes, short enough to lose little
   play?
3. Should `Empty` with `hadPet` roll back (proposed), or just keep the gate closed and ask the user?
4. An explicit "force downgrade" (console only, after a backup)? Proposed: no, USB only.
