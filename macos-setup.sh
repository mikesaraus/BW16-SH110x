#!/usr/bin/env bash
# One-time macOS setup for building/flashing BW16-SH110x.
# Installs arduino-cli, the Realtek AmebaD core (3.1.8), and Rosetta 2 on
# Apple Silicon (the Ameba toolchain is x86_64-only). Safe to re-run:
# each step is skipped if it's already in place.

set -euo pipefail

CORE="realtek:AmebaD"
CORE_VERSION="3.1.8"
BOARDS_URL="https://raw.githubusercontent.com/Ameba-AIoT/ameba-arduino-d/master/Arduino_package/package_realtek_amebad_index.json"

# 1. Rosetta 2 (Apple Silicon only).
if [[ "$(uname -m)" == "arm64" ]]; then
  if /usr/bin/pgrep -q oahd; then
    echo "[ok] Rosetta 2 already installed."
  else
    echo "[..] Installing Rosetta 2 (needed for the x86_64 Ameba toolchain)..."
    softwareupdate --install-rosetta --agree-to-license
  fi
fi

# 2. arduino-cli (via Homebrew).
if command -v arduino-cli >/dev/null 2>&1; then
  echo "[ok] arduino-cli already installed: $(arduino-cli version | head -1)"
else
  if ! command -v brew >/dev/null 2>&1; then
    echo "Homebrew not found. Install it from https://brew.sh then re-run." >&2
    exit 1
  fi
  echo "[..] Installing arduino-cli..."
  brew install arduino-cli
fi

# 3. Config + board-manager URL (only add ours if it isn't already listed).
# config init fails if a config already exists, so ignore that case.
arduino-cli config init >/dev/null 2>&1 || true
if arduino-cli config dump 2>/dev/null | grep -q "package_realtek_amebad_index.json"; then
  echo "[ok] Realtek board URL already configured."
else
  echo "[..] Adding Realtek board-manager URL..."
  arduino-cli config add board_manager.additional_urls "$BOARDS_URL" 2>/dev/null \
    || arduino-cli config set board_manager.additional_urls "$BOARDS_URL"
fi

# 4. Core index + install.
echo "[..] Updating core index..."
arduino-cli core update-index

if arduino-cli core list 2>/dev/null | grep -q "^${CORE}.*${CORE_VERSION}"; then
  echo "[ok] ${CORE}@${CORE_VERSION} already installed."
else
  echo "[..] Installing ${CORE}@${CORE_VERSION}..."
  arduino-cli core install "${CORE}@${CORE_VERSION}"
fi

echo
echo "Setup complete. Now plug in the board and run:  ./macos-flash.sh"
