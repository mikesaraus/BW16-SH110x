# BW16-SH110x

A WiFi deauther and network tool for the Realtek Ameba D (RTL8720DN / Ai-Thinker BW16) platform, with both a responsive **WebUI** and an optional **SH110x OLED + buttons** control mode.

> **For authorized testing only.** Use this exclusively on networks and devices you own or have explicit permission to test. Deauthentication and the other attacks here disrupt service for every client on the target and are illegal to run against networks you don't control.

---

## Features

- **Tested on Realtek Ameba Board (AmebaD) version 3.1.8**
- **Dual control modes:**
  - **WebUI mode** (default) — connect to the device's own access point and drive everything from a browser
  - **Display mode** — when an SH110x 128×128 OLED is connected, navigate and launch attacks with onboard buttons (auto-detected at boot)
- **Attacks:** Deauth, All-Deauth, Beacon flood, Authentication flood, Association flood
- **WiFi scanning** with channel/RSSI/BSSID
- **Continuous, full-rate deauth** (no artificial throttle — see *Notes on behavior*)
- **Prebuilt binaries** in `bin/` for quick flashing with Realtek's ImageTool

---

## Hardware

- **Board:** RTL8720DN — e.g. **Ai-Thinker BW16** (FQBN `realtek:AmebaD:Ai-Thinker_BW16`)
- **USB-serial:** onboard CH340 (BW16 kit) or an external 3.3 V USB-TTL adapter wired to the LOG UART
- **Optional display:** 128×128 OLED using the **SH110x** controller (e.g. SH1107), I²C address `0x3C`
- **Optional buttons** (pins set in `Settings.h`): `DOWN=PA27`, `UP=PA12`, `OK=PA13`, `BACK=PB3`

---

## Repository layout

| Path | What it is |
|---|---|
| `BW16-SH110x/BW16-SH110x.ino` | Sketch entry point (`setup()` / `loop()`) |
| `BW16-SH110x/Settings.h` | AP SSID/password, display size, button pins |
| `BW16-SH110x/WebUI.h` | HTTP server, scan, attack dispatch, frame flood loop |
| `BW16-SH110x/Display.h` | OLED menus and button navigation |
| `BW16-SH110x/wifi_cust_tx.{h,cpp}` | Raw 802.11 frame builders (deauth/beacon/auth/assoc) |
| `BW16-SH110x/libraries/` | Bundled Adafruit GFX / SH110X / BusIO libraries |
| `bin/` | Prebuilt flash images (boot loaders + application image) |

---

## Configuration

Edit `BW16-SH110x/Settings.h` before building:

```c
#define WIFI_SSID "YourDeviceAP"   // the AP this device broadcasts for the WebUI
#define WIFI_PASS "YourPassword"   // AP password (8+ chars)
```

When running in WebUI mode the device hosts its own access point; join it and browse to the device (Ameba softAP default is typically **`http://192.168.1.1`**).

---

## 1. Install board support (Arduino IDE)

1. **Arduino IDE → Preferences → Additional Boards Manager URLs**, add:
   ```
   https://raw.githubusercontent.com/Ameba-AIoT/ameba-arduino-d/master/Arduino_package/package_realtek_amebad_index.json
   ```
2. **Tools → Board → Boards Manager**, search **AmebaD**, install **version 3.1.8** (tested).
3. **Tools → Board →** select **Ai-Thinker BW16 (RTL8720DN)** (or your compatible RTL8720DN board).

---

## 2. Flashing

The two `*_boot_all.bin` files are bootloaders and rarely change. The firmware you edit lives in the **application image** (`km0_km4_image2.bin`). Flash layout:

| Image | Address | File |
|---|---|---|
| KM0 boot | `0x08000000` | `km0_boot_all.bin` |
| KM4 boot | `0x08004000` | `km4_boot_all.bin` |
| **Application** | `0x08006000` | **`km0_km4_image2.bin`** |

### Entering download (UART) mode

The RTL8720DN must be in download mode to accept a flash:

> **Hold `DL`** (a.k.a. BURN/BOOT) → **tap `RST`** (a.k.a. EN/CEN) → **release `DL`.**
> `DL` must still be held at the moment you release `RST`. The OLED goes dark when it's in download mode.

If a flasher shows a **"wait 5s" countdown**, do the combo **during** that countdown.

### Flashing on Windows — Arduino IDE (simplest)

1. Open `BW16-SH110x/BW16-SH110x.ino`, select the BW16 board.
2. Click **Upload**. When it prompts, enter download mode (combo above). Windows handles the default 1,500,000 baud fine.

### Flashing on Windows — ImageTool (prebuilt bins)

1. Open **ImageTool_Amebad**, Chip Select **AmebaD(8721d)**, pick your COM port, Baudrate **1500000**.
2. Load the three images at the addresses in the table above (use the fresh `bin/km0_km4_image2.bin` for the application row).
3. Click **Download**, then enter download mode on the board.

   ![ImageTool_Amebad Configuration](screenshot-imager-tool-config.png)

### Flashing on macOS (arduino-cli)

macOS's built-in CH340 driver **cannot set the default 1,500,000 baud** the Ameba tool uses (you'll see `setattr stage 1 failed`). Use the board's **921600** upload-speed option instead — that rate works.

```bash
# 1. Toolchain
brew install arduino-cli
arduino-cli config init
arduino-cli config set board_manager.additional_urls \
  https://raw.githubusercontent.com/Ameba-AIoT/ameba-arduino-d/master/Arduino_package/package_realtek_amebad_index.json
arduino-cli core update-index
arduino-cli core install realtek:AmebaD@3.1.8

# 2. Find the port (CH340 shows up as /dev/cu.usbserial-*)
ls /dev/cu.usbserial-*

# 3. Build + flash at 921600 (NOT the default 1500000)
arduino-cli compile \
  --fqbn realtek:AmebaD:Ai-Thinker_BW16:UploadBaudrate=921600 \
  --libraries ./BW16-SH110x/libraries \
  -p /dev/cu.usbserial-XXXX --upload \
  ./BW16-SH110x
```

When the tool prints `Please enter the upload mode manually(wait 5s)` and counts `05 04 03 02 01`, do the **DL → RST → DL** combo. Success looks like:

```
Uploading......................................
    Upload Image done.
All images are sent successfully!
```

Then tap **RST** (alone) to boot the new firmware.

> On Apple Silicon the Ameba toolchain is x86_64 and runs under **Rosetta 2** (`softwareupdate --install-rosetta` if missing).

---

## Usage

- **WebUI mode (default):** join the device's AP, open `http://192.168.1.1`, scan, pick target(s), and start an attack. Use **Stop** to end it.
- **Display mode:** with an SH110x OLED attached, use the onboard buttons to scan and launch attacks. Press **Back** at the home screen to toggle modes.

### Notes on behavior

- **The WebUI becomes unreachable while a deauth is running — this is normal.** The BW16 has a single radio; to attack it hops to the target's channel, so its own AP (and your WebUI connection) goes off-channel. The full-rate flood also leaves little time to serve HTTP. Stop the attack and the WebUI returns.
- **No display and locked out of the WebUI? Just reboot** (tap `RST` or power-cycle). Attack state is not saved to flash — the board boots clean with no attack running.

---

## Troubleshooting

| Symptom | Cause / Fix |
|---|---|
| `setattr stage 1 failed` on macOS | Built-in CH340 driver can't set 1500000 baud → flash with `UploadBaudrate=921600`. |
| `error: Enter Uart Download Mode` | Board wasn't in download mode when the tool flooded → do the DL/RST combo during the 5-second countdown. |
| No `/dev/cu.usbserial-*` (macOS) / no COM port (Windows) | Charge-only cable, bad connector, or missing CH340 driver. Try another **data** cable, a direct port, and (Windows) install the CH340 driver. |
| Deauth "runs" but target never drops | You're on an old build — ensure the throttle-free firmware is flashed (`bin/km0_km4_image2.bin`, or rebuild from source). |

---

## Code Credits

Based on and inspired by:

- [tesa-klebeband/RTL8720dn-Deauther](https://github.com/tesa-klebeband/RTL8720dn-Deauther)
- [warwick320/NovaX-5G-RTL8720dn-Bw16-Deauther](https://github.com/warwick320/NovaX-5G-RTL8720dn-Bw16-Deauther)
- WebUI CSS based on [Spacehuhn's esp8266_deauther](https://github.com/spacehuhntech/esp8266_deauther)

---

## License

This project is for **educational and research purposes only.**
Use responsibly and only on networks you own or have explicit permission to test.
