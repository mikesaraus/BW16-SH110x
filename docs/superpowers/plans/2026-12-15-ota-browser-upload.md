# OTA Browser-Push Firmware Update — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the user flash new BW16 firmware from the WebUI — pick `km0_km4_image2.bin`, upload, device writes it to the inactive OTA slot, verifies, and reboots into it.

**Architecture:** A self-contained `OTA_Update.h` wraps the Ameba flash API (choose inactive slot, erase, stream-write skipping the 8 signature bytes, verify checksum, stamp signature last, reboot). `WebUI.h` gains a streaming `POST /ota` route (headers parsed first, body streamed straight to flash — never buffered) and a Firmware Update UI section whose JS computes the mod-2³² checksum and uploads via `XMLHttpRequest` for a progress bar.

**Tech Stack:** Arduino (Ameba AmebaD core, RTL8720DN), `flash_api.h`/`sys_api.h`, plain HTML/CSS/vanilla JS in a C++ raw string.

**Spec:** `docs/superpowers/specs/2026-12-15-ota-browser-upload-design.md`

## Global Constraints

- Flash slots: `OTA_ADDRESS_1 = 0x6000`, `OTA_ADDRESS_2 = 0x106000`; one image ≤ `0x100000` bytes. Bootloader checks OTA2 first.
- Signatures: `OTA_VALID = 0x35393138`, `OTA_VALID2 = 0x31313738`; `OTA_VALID_CHECKSUM = 0xD7 + 0xD1` (= 424 = sum of the 8 image-start signature bytes).
- Image artifact = `km0_km4_image2.bin`; its first 8 bytes are the signature placeholder and are **not** written to flash during streaming.
- Checksum = sum of all image bytes mod 2³². On-device: `sum(flash slot, len) − 8·0xFF + OTA_VALID_CHECKSUM`.
- Signature is stamped **only after** the checksum verifies. Any failure → mark new slot invalid, keep old slot valid, no reboot.
- No attack may run during OTA (single radio): set `isDeauthing = false` on entry.
- Keep macOS/Bash-3.2 and existing-style conventions; no new Arduino library dependency. Credit AnchorOTA (`MXV3A/BW16-OTA-Updates`) in a comment.
- C++ raw strings in `WebUI.h` must not contain the literal sequence `)"`; embedded JS uses no `"` characters.

## Review Focus

- **Image larger than one slot** (`len > 0x100000`): reject before erasing; respond error, firmware untouched. → Task 1 (`ota_begin`), Task 2 (query validation).
- **Short/stalled upload** (client disconnects mid-stream, fewer than `len` bytes): `ota_write` loop ends without commit → abort, HTTP 500, no reboot. → Task 2.
- **Both slots invalid / signature read fails** (`choose_slot` can't tell which image runs): abort, never guess a slot. → Task 1.
- **Checksum mismatch** (corrupt transfer, wrong file): no signature stamped; old firmware still boots. → Task 1 (`ota_verify_and_commit`), Task 3 (JS sends matching sum).
- **Upload attempted while an attack is running:** force-stop it so the radio stays on the link's channel. → Task 2.

---

### Task 1: `OTA_Update.h` flash module

**Files:**
- Create: `BW16-SH110x/OTA_Update.h`

**Interfaces — Produces:**
- `bool ota_begin(uint32_t imageLen);` — choose inactive slot + erase; false if no valid slot or `imageLen == 0 || imageLen > 0x100000`.
- `bool ota_write(const uint8_t *data, uint32_t n);` — stream writer; silently drops the first 8 bytes of the overall image, writes the rest to `slotNew + (offset−8)`; tracks bytes seen.
- `bool ota_verify_and_commit(uint32_t expectedSum);` — recompute checksum from flash; on match stamp `OTA_VALID`/`OTA_VALID2` at `slotNew`, mark `slotOld` word0 invalid, read back to confirm; else false.
- `void ota_abort(void);` — mark `slotNew` invalid, restore `slotOld` valid.
- `void ota_reboot(void);` — `sys_reset()`.
- Module-static state: `flash_t`, `slotNew`, `slotOld`, `bytesSeen`.

- [ ] **Step 1: Write the module** — `extern "C"` include `flash_api.h`, `sys_api.h`; constants from Global Constraints; the five functions above. `ota_begin` reads both slot signatures (`flash_read_word`); OTA2 valid → write OTA1, else OTA1 valid → write OTA2, else return false; then `flash_erase_sector` for `ceil(len/4096)` sectors. `ota_write` uses `flash_stream_write`. `ota_verify_and_commit` uses `flash_stream_read` in 512-B chunks. Mirror AnchorOTA.cpp's exact arithmetic (credited in a header comment).

- [ ] **Step 2: Static verification** — re-read the file against AnchorOTA.cpp: slot-choice branches, skip-first-8, checksum adjustment (`− 8·0xFF + 424`), signature order (new valid, then old invalid). Confirm no write happens before `ota_begin` succeeds and no signature write before checksum match.

- [ ] **Step 3: Commit**
```bash
git add BW16-SH110x/OTA_Update.h
git commit -m "feat(ota): flash module for dual-slot OTA (write inactive slot, verify, commit)"
```

### Task 2: Streaming `POST /ota` route in `WebUI.h`

**Files:**
- Modify: `BW16-SH110x/WebUI.h` (add `#include "OTA_Update.h"`; restructure the `web_stable()` request read to parse headers first; add the `/ota` branch).

**Interfaces — Consumes:** Task 1 functions. **Produces:** HTTP `POST /ota?len=<bytes>&sum=<hexOrDecimal>` with the raw image as the body.

- [ ] **Step 1: Header-first read** — replace the single `while (client.available()) request += ...` slurp with: read the request line + headers up to `\r\n\r\n` into a bounded `String`; parse method, path (reuse `parseRequest`), and `Content-Length`. For every non-`/ota` path, read the remaining (small) body as today and dispatch unchanged.

- [ ] **Step 2: `/ota` handler** — on `POST /ota`: `isDeauthing = false`; parse `len` and `sum` from the query; reject (`respond 400`) unless `0 < len ≤ 0x100000` and `len == Content-Length`; `ota_begin(len)` (500 on fail); loop `client.read()` into a 512-B buffer feeding `ota_write`, with a recv timeout, until `len` bytes consumed; short read/timeout → `ota_abort()` + 500; `ota_verify_and_commit(sum)` → 200 `"OK"` then `ota_reboot()`, else `ota_abort()` + 500 with reason.

- [ ] **Step 3: Static verification** — trace that a failure at each stage leaves the old slot valid and does not reboot; that the non-OTA path still behaves as before; that no `)"` sequence was introduced.

- [ ] **Step 4: Commit**
```bash
git add BW16-SH110x/WebUI.h
git commit -m "feat(ota): stream POST /ota body straight to flash (no full-image buffering)"
```

### Task 3: Firmware Update UI + checksum (the testable piece)

**Files:**
- Modify: `BW16-SH110x/WebUI.h` (new `<h2>Firmware Update</h2>` section + JS in the existing `<script>`).
- Create: `scratchpad` node test `ota-checksum.test.mjs` (verification only, not shipped).

**Interfaces — Consumes:** `POST /ota?len&sum`. **Produces:** UI section with `#fwFile`, `#fwFlash`, `<progress id="fwProgress">`, `#fwStatus`.

- [ ] **Step 1: Write the failing checksum test** — node test asserting `otaSum(bytes)` returns the mod-2³² sum:
```js
// otaSum: (Uint8Array) -> number (unsigned 32-bit)
assert.equal(otaSum(new Uint8Array([0x35,0x39,0x31,0x38,0x31,0x31,0x37,0x38])), 424);
assert.equal(otaSum(new Uint8Array([0xFF,0xFF])), 510);
// overflow wraps at 2^32
assert.equal(otaSum(new Uint8Array(Array(17000000).fill(0xFF))) >= 0, true);
```

- [ ] **Step 2: Run it, confirm it fails** — `node ota-checksum.test.mjs` → ReferenceError/assert fail.

- [ ] **Step 3: Implement** — add to the WebUI JS an `otaSum` using `>>> 0` to stay unsigned; the file-flash handler reads the File as `ArrayBuffer`, computes `len`+`sum`, and `XMLHttpRequest`-POSTs the raw file to `/ota?len=&sum=` with `upload.onprogress` → `#fwProgress`; disables the button and shows status; on load success shows "rebooting ~10 s", on error shows the response text. Add the HTML section (warning text, file input with a `<label>`, button, progress, `role="status"`) and small CSS reusing existing tokens. Copy the same `otaSum` into the node test file to run step 4.

- [ ] **Step 4: Run the test, confirm it passes** — `node ota-checksum.test.mjs` → all assertions pass. Then extract the page `<script>` and `node --check` it.

- [ ] **Step 5: Commit**
```bash
git add BW16-SH110x/WebUI.h
git commit -m "feat(ota): firmware-update UI with upload progress and client checksum"
```

### Task 4: User docs

**Files:**
- Create: `guides/OTA-UPDATE.md`

- [ ] **Step 1: Write the guide** — which artifact (`km0_km4_image2.bin`) and its macOS path (`~/Library/Arduino15/packages/realtek/tools/ameba_d_tools/<ver>/`), the one-time serial prerequisite, step-by-step upload, the dual-slot safety note, and the standing rule that every OTA build must itself include the OTA feature (else serial-recoverable only).

- [ ] **Step 2: Commit**
```bash
git add guides/OTA-UPDATE.md
git commit -m "docs: BW16 OTA browser-update guide"
```
