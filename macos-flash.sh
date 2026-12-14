#!/usr/bin/env bash
# Build + flash BW16-SH110x on macOS at 921600 baud (the default 1500000
# fails on the built-in CH340 driver). Auto-detects the CH340 serial port.
#
# Usage:
#   ./macos-flash.sh            # auto-detect port
#   ./macos-flash.sh /dev/cu.usbserial-110   # or pass it explicitly
#
# Put the board in DOWNLOAD MODE first:
#   hold DL -> tap RST -> release DL  (during the tool's 5s countdown)

set -euo pipefail

FQBN="realtek:AmebaD:Ai-Thinker_BW16:UploadBaudrate=921600"
SKETCH_DIR="$(cd "$(dirname "$0")" && pwd)/BW16-SH110x"

# 1. Resolve the port: use $1 if given, else find a single usbserial device.
if [[ $# -ge 1 ]]; then
  PORT="$1"
else
  # Build the list with a plain glob (macOS ships Bash 3.2, which has no
  # mapfile). If the glob doesn't match, the literal pattern won't -e exist.
  PORTS=()
  for p in /dev/cu.usbserial-*; do
    [[ -e "$p" ]] && PORTS+=("$p")
  done
  if [[ ${#PORTS[@]} -eq 0 ]]; then
    echo "No /dev/cu.usbserial-* port found. Is the board plugged in?" >&2
    exit 1
  elif [[ ${#PORTS[@]} -gt 1 ]]; then
    echo "Multiple ports found; pass one explicitly:" >&2
    printf '  %s\n' "${PORTS[@]}" >&2
    exit 1
  fi
  PORT="${PORTS[0]}"
fi

echo "Sketch: $SKETCH_DIR"
echo "Port:   $PORT"
echo "FQBN:   $FQBN"
echo

# 2. Compile + upload in one step.
arduino-cli compile \
  --fqbn "$FQBN" \
  --libraries "$SKETCH_DIR/libraries" \
  -p "$PORT" --upload \
  "$SKETCH_DIR"

echo
echo "Done. (If upload failed with 'Enter Uart Download Mode', redo the"
echo "DL->RST combo and run this again.)"
