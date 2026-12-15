# OTA browser-push firmware update — design

Date: 2026-12-15
Status: proposed (awaiting approval)

## Intent / why

Flashing the BW16 (RTL8720DN) currently requires a USB-serial cable and the
ImageTool/`flash.sh` procedure. The user wants to push new firmware **from the
WebUI in a browser** — pick a `.bin`, upload, device reboots into the new
build — with no desktop helper tool and no file hosting. First flash stays
wired; every build after that goes over WiFi.

This is "approach A" chosen from the earlier options (browser push vs. URL pull
vs. library + desktop helper).

## Goals

- A **Firmware Update** section in the existing WebUI: file picker, Flash
  button, progress bar, clear status/errors.
- Browser uploads the raw `km0_km4_image2.bin`; the device streams it straight
  to the **inactive** OTA slot, verifies a checksum, stamps the valid
  signature, and reboots.
- No PC-side tool, no file server. Works on a stock 2 MB BW16.
- RAM-safe: the image (~1 MB) is never buffered whole; it streams in small
  chunks to flash.

## Non-goals

- HTTPS, authentication, signed/encrypted images, rollback UI. (Out of scope;
  this is a lab tool on a trusted local network.)
- Changing the serial-flash path or the bootloader/partition layout.
- OTA over the internet / cloud pull (that was approach B).

## Anti-goals (would make this a failure even if it "works")

- Any path where a **failed or interrupted upload bricks the board.** The
  dual-slot + signature-last design must hold: a bad upload leaves the running
  firmware bootable.
- Buffering the whole image in RAM (will crash the device).
- Silently flashing the wrong artifact.

## Constraints (verified against the hardware/SDK)

- **Flash layout (stock 2 MB BW16):** OTA1 at `0x06000`, OTA2 at `0x106000`.
  One slot holds one image (<= `0x100000`, 1 MB). Bootloader checks **OTA2
  first**, boots it if its signature is valid, else OTA1.
- **Image format:** the artifact is `km0_km4_image2.bin` (Arduino IDE "Verify"
  output). It **begins with 8 signature bytes** `35 39 31 38 31 31 37 38`
  (= `OTA_VALID` `0x35393138` LE then `OTA_VALID2` `0x31313738` LE).
- **Flash primitives** (Ameba core, included `extern "C"`): `flash_api.h`
  (`flash_t`, `flash_stream_write`, `flash_stream_read`, `flash_erase_sector`,
  `flash_read_word`, `flash_write_word`) and `sys_api.h` (`sys_reset`). These
  are exactly what the community `AnchorOTA` library uses, so they are
  available to a sketch in this project.
- **Checksum:** sum of **all** image bytes, mod 2^32. On-device it is computed
  back from flash using AnchorOTA's trick: the 8 slot-start bytes are erased
  (0xFF each) during the write, so `sum(flash) - 8*0xFF + OTA_VALID_CHECKSUM`
  (`OTA_VALID_CHECKSUM = 0xD7 + 0xD1 = 424`, which equals the sum of the 8
  signature bytes) reproduces the full-image sum.
- **Single radio:** during OTA no attack may run (channel hopping would drop
  the link). Upload travels over the live STA/AP link on its own channel.

## Approaches (recap)

- **A — browser push (chosen):** matches "upload page"; no extra tooling;
  dual-slot makes it safe. Cost: a streaming change to the HTTP request
  handler + replicating AnchorOTA's flash/checksum/signature logic.
- B — URL pull: less device code but needs a file server and plain HTTP only.
- C — library + `UploadServer.py`: least code but a desktop tool, not a
  browser page.

Credit: the flash/checksum/signature algorithm is adapted from
`MXV3A/BW16-OTA-Updates` (AnchorOTA), the same way the WebUI CSS credits
Spacehuhn.

## Design

### Client (WebUI)

A new `<h2>Firmware Update</h2>` section at the bottom of the existing page
(my call — a dedicated section, not a separate route; the SPA is fine, the
device only goes offline during the reboot):

- `<input type="file" accept=".bin">` + a **Flash firmware** button, behind a
  short danger-styled warning (what file to pick, that it reboots, that a
  wrong/garbage image boots to failure recoverable only over serial).
- A progress bar (`<progress>`), a live status line (`role="status"`), and a
  disabled state while flashing (no double-submit, attacks blocked).
- JS reads the file as an `ArrayBuffer`, computes the mod-2^32 byte sum, then
  uploads with **`XMLHttpRequest`** (for `upload.onprogress`) as
  `POST /ota?len=<bytes>&sum=<hex>` with the **raw file** as the body
  (`Content-Type: application/octet-stream`; `Content-Length` set
  automatically). On success: "Update written — device rebooting, it will drop
  offline for ~10 s." On error: show the device's reason, unchanged firmware.

### Device

New module `BW16-SH110x/OTA_Update.h` (self-contained, project style — no new
library dependency):

- Constants: `OTA_ADDRESS_1 0x6000`, `OTA_ADDRESS_2 0x106000`,
  `OTA_VALID 0x35393138`, `OTA_VALID2 0x31313738`, `OTA_INVALID` (any non-valid),
  `SECTOR 4096`.
- `ota_choose_slot()` — read both slot signatures; pick the inactive slot
  (OTA2 valid → write OTA1; OTA1 valid → write OTA2). If neither is valid or a
  read fails, **abort** (don't guess — matches AnchorOTA, prevents hard fault).
- `ota_erase(len)` — erase `ceil(len/4096)` sectors of the target slot.
- `ota_write(data, n)` — stream writer with the **skip-first-8** rule: the
  first 8 bytes of the stream (the image's signature placeholder) are *not*
  written (the real signature is stamped last); subsequent bytes go to
  `slotNew + offset`.
- `ota_verify_and_commit(expectedSum)` — recompute the checksum from flash;
  on match, write `OTA_VALID`/`OTA_VALID2` to `slotNew`, mark `slotOld` word 0
  `OTA_INVALID`, verify the signature read-back; return success.
- `ota_abort()` — mark `slotNew` invalid, restore `slotOld` valid.
- `ota_reboot()` — `sys_reset()`.

### HTTP handler (the streaming change)

`web_stable()` currently slurps the whole request into a `String`. Change the
read so it first reads the **headers** (up to `\r\n\r\n`), parses method +
path + `Content-Length`. Then:

- `POST /ota`: stop any attack (`isDeauthing = false`), parse `len`/`sum` from
  the query, sanity-check `len` (`0 < len <= 0x100000` and matches
  `Content-Length`), `ota_choose_slot()` + `ota_erase(len)`, then loop
  `client.read()` into a 512 B buffer feeding `ota_write()` until `len` bytes
  are consumed (with a receive timeout). Then `ota_verify_and_commit(sum)`.
  Write a small HTTP 200/500 response with the result; on success
  `ota_reboot()`.
- Everything else: behaves exactly as today (read the small remaining body,
  dispatch by path).

### Failure handling

- Choose-slot fail, bad `len`, short read / timeout, or checksum mismatch →
  `ota_abort()`, HTTP 500 with reason, **no reboot**. Running firmware intact.
- Signature is written **only** after a verified checksum, so a partial write
  can never be booted.

## What's left to the builder

- Exact Ameba include paths / any `extern "C"` wrapper needed for
  `flash_api.h` / `sys_api.h` in this core version (mirror AnchorOTA.cpp).
- Precise `client.read()` timeout/retry tuning for a ~1 MB upload.
- Minor CSS for the warning/progress styling (reuse existing tokens).
- User doc: on macOS the artifact is at
  `~/Library/Arduino15/packages/realtek/tools/ameba_d_tools/<ver>/km0_km4_image2.bin`
  after a "Verify"; and the standing rule that **every** OTA build must itself
  include this OTA feature or you lose future OTA (still serial-recoverable).

## Risks / honest limits

- **Cannot be tested from this environment** (no hardware flash here). First
  OTA must be validated on the board. Dual-slot keeps the risk low:
  worst realistic case is "update didn't take, device still runs the old
  firmware," or (wrong/garbage valid-checksum image) "boot fails → recover via
  one serial reflash."
- Uploading a build that lacks this OTA feature = no more OTA until a serial
  reflash. Documented, not preventable in firmware.
- No auth: anyone who can reach the WebUI can flash it. Acceptable for a lab
  tool on a trusted network; noted as a non-goal.
