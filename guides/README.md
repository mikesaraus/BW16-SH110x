# guides — offline flashing tools

Local copies of the tools needed to set up and flash the BW16, kept here in case
the upstream links move (the original Realtek ImageTool link already did).

## `package_realtek_amebad_index.json`

Arduino **Additional Boards Manager** index for the Realtek AmebaD core (BW16 / RTL8720DN).

- **Use:** Arduino IDE → Preferences → *Additional Boards Manager URLs* → paste the
  upstream URL below (or use this local copy), then Boards Manager → install **AmebaD 3.1.8**.
- **Upstream:** <https://raw.githubusercontent.com/Ameba-AIoT/ameba-arduino-d/master/Arduino_package/package_realtek_amebad_index.json>

## `Arduino_MP_ImageTool_1_N_2.5.10.zip`

Realtek's Windows **ImageTool** GUI (MP ImageTool **v2.5.10**) for flashing AmebaD `.bin`
files. Unzip and run `Ameba_1-N_MP_ImageTool.exe` on Windows. See the main
[README](../README.md) → *Flashing on Windows — ImageTool*.

Zip contents: `Ameba_1-N_MP_ImageTool.exe`, `Floaders/floader_rtl872xd.bin`, `Setting.ini`,
`Newtonsoft.Json.dll`, `ShellProgressBar.dll`, `ChangeLog.txt`.

- **Upstream:** <https://github.com/Ameba-AIoT/ameba-arduino-d/blob/master/Ameba_misc/Image_Releated/Arduino_MP_ImageTool_1_N_2.5.10.zip>
- **Note:** the old `ambiot/ambd_sdk` ImageTool link is dead — that repo moved to the
  **Ameba-AIoT** org.

## `links.txt`

The upstream download links (board index + ImageTool), with pointers to the local
copies above. Moved here from the repo root.

## `wiring-diagram.svg`

Project wiring guide (first-party, not a third-party tool): OLED over I²C and the four
buttons to GND. Shown in the main [README](../README.md) → *Hardware → Wiring*.

## `screenshot-imager-tool-config.png`

ImageTool configuration screenshot used in the Windows flashing guide.

---

The ImageTool and board index above are third-party tools from Realtek / Ameba-AIoT,
bundled here for convenience; all rights belong to their respective authors.
