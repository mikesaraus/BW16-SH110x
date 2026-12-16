# OTA firmware update (flash over WiFi from the Web UI)

After the **first** USB-serial flash, you can push new firmware to the BW16
from a browser — no cable, no extra tools. The Web UI has a **Firmware Update
(OTA)** section at the bottom of the page.

## How it works (and why it can't brick the board)

The RTL8720DN has **two firmware slots** (OTA1 at `0x6000`, OTA2 at
`0x106000`). An upload is written to the slot that is **not** currently
running. The slot's "valid" signature is written **last**, only after the whole
image arrives and its checksum verifies. So a failed, corrupt, or interrupted
upload leaves the running firmware untouched and bootable — worst case, the
update simply "didn't take."

The browser computes a checksum over the file and sends it with the upload; the
device re-computes it from flash and refuses to switch slots unless they match.

## One-time prerequisite

Flash the firmware over USB-serial **once** the normal way (see the macOS /
Windows flashing guides in this folder). That first image lands in OTA1 and
enables OTA for every update after it.

> **Keep OTA alive:** every image you flash over OTA must itself be built from
> this firmware (i.e. still contain the OTA feature). If you ever OTA a build
> that lacks it, you lose OTA and must USB-reflash once to get it back.

## Which file to upload

Upload **`km0_km4_image2.bin`** — the image the Arduino toolchain produces when
you run **Verify** (not the `*_boot_*` bins, and not the full-flash image).

On macOS it is written to:

```
~/Library/Arduino15/packages/realtek/tools/ameba_d_tools/<version>/km0_km4_image2.bin
```

(On Windows: `C:\Users\<you>\AppData\Local\Arduino15\packages\realtek\tools\ameba_d_tools\<version>\km0_km4_image2.bin`.)

Build it by opening the sketch in the Arduino IDE and clicking **Verify** (the
checkmark). You do **not** need to click Upload — Verify alone produces the
`.bin`.

## Steps

1. Build the firmware (**Verify** in the Arduino IDE) to produce
   `km0_km4_image2.bin`.
2. Open the BW16 Web UI in a browser (same network as the board).
3. Scroll to **Firmware Update (OTA)**.
4. **Choose** the `km0_km4_image2.bin` file.
5. Click **Flash firmware**. Watch the progress bar.
6. On success the status shows *"Update written. Device is rebooting."* The
   board reboots and drops offline for ~10 seconds, then comes back on the new
   firmware.

## If something goes wrong

- **"Update failed: checksum/verify failed"** — the transfer was corrupted or
  the wrong file was chosen. Nothing was switched; the current firmware still
  runs. Rebuild/re-choose and retry.
- **"Cannot start OTA: no valid inactive slot"** — the device couldn't identify
  the running image (unusual). USB-reflash once to restore a clean slot layout.
- **"Connection lost"** right at the end — often just the reboot closing the
  socket after a *successful* write. Wait ~10 s and reconnect; if the firmware
  didn't change, retry.
- **Board won't boot after an update** — only possible if a *valid-checksum but
  non-functional* image was flashed. Recover with a single USB-serial reflash.

## Notes

- There is **no authentication** on the update endpoint. Anyone who can reach
  the Web UI can flash the board. Use it only on a trusted network.
- An upload force-stops any running attack (the radio can't hop channels and
  receive the upload at the same time).
- Transport is plain HTTP over your local link; the image itself is integrity-
  checked by the checksum + dual-slot signature, not encrypted.
