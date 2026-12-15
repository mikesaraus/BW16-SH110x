#ifndef OTA_UPDATE_H
#define OTA_UPDATE_H

// Dual-slot OTA for the BW16 / RTL8720DN, driven byte-by-byte from an HTTP
// upload (see WebUI.h, POST /ota) instead of a raw socket.
//
// The flash layout, signatures, checksum arithmetic and the "stamp the valid
// signature last" safety are adapted from the AnchorOTA library
// (MXV3A/BW16-OTA-Updates, github.com/MXV3A/BW16-OTA-Updates), the same way
// this project's WebUI CSS is adapted from Spacehuhn. Credit to its author.
//
// Safety model: new firmware is written to the *inactive* slot. The slot's
// valid signature is written only after the whole image is received and its
// checksum verifies, so a truncated, corrupt or interrupted upload can never
// be booted - the currently running firmware stays valid and bootable.

#include "Arduino.h"

#ifdef __cplusplus
extern "C" {
#endif
#include "flash_api.h"
#include "sys_api.h"
#ifdef __cplusplus
}
#endif

// Flash offsets of the two OTA image slots (stock 2 MB BW16 layout).
#define OTA_SLOT_1 0x6000
#define OTA_SLOT_2 0x106000
#define OTA_SLOT_SPAN (OTA_SLOT_2 - OTA_SLOT_1)  // max image size, 0x100000

// First-word signatures marking a slot valid. An image's first 8 bytes carry
// these (35 39 31 38 / 31 31 37 38); we never write those 8 from the stream -
// we stamp them here after verification.
#define OTA_SIG_VALID 0x35393138
#define OTA_SIG_VALID2 0x31313738
#define OTA_SIG_INVALID 0x35393130  // anything that is not OTA_SIG_VALID
// Sum of the 8 signature bytes (0x35+0x39+0x31+0x38+0x31+0x31+0x37+0x38 = 424).
#define OTA_SIG_CHECKSUM (0xD7 + 0xD1)

#define OTA_SECTOR 4096
#define OTA_HDR_SKIP 8  // image signature bytes, not written from the stream

static flash_t ota_flash;
static uint32_t ota_slot_new = 0xFFFFFFFF;
static uint32_t ota_slot_old = 0xFFFFFFFF;
static uint32_t ota_image_len = 0;
static uint32_t ota_bytes_seen = 0;  // total image bytes fed so far (incl. the skipped 8)

// Pick the inactive slot to write. The bootloader checks slot 2 first, so if
// slot 2 is valid we overwrite slot 1, otherwise we overwrite slot 2. If
// neither slot reads as valid we refuse: we cannot tell which image is
// running, and guessing risks overwriting the live one.
static bool ota_choose_slot() {
  uint32_t sig1 = 1, sig2 = 1;
  flash_read_word(&ota_flash, OTA_SLOT_1, &sig1);
  flash_read_word(&ota_flash, OTA_SLOT_2, &sig2);
  if (sig1 == 1 || sig2 == 1) {
    Serial.println("OTA: signature read failed");
    return false;
  }
  if (sig2 == OTA_SIG_VALID) {
    ota_slot_new = OTA_SLOT_1;
    ota_slot_old = OTA_SLOT_2;
    return true;
  }
  if (sig1 == OTA_SIG_VALID) {
    ota_slot_new = OTA_SLOT_2;
    ota_slot_old = OTA_SLOT_1;
    return true;
  }
  Serial.println("OTA: no valid slot - cannot identify running image");
  return false;
}

// Choose the slot and erase enough sectors to hold the image. Returns false on
// a bad length or when no slot can be chosen; nothing is erased in that case.
static bool ota_begin(uint32_t imageLen) {
  if (imageLen == 0 || imageLen > OTA_SLOT_SPAN) {
    Serial.println("OTA: image length out of range");
    return false;
  }
  if (!ota_choose_slot()) return false;
  ota_image_len = imageLen;
  ota_bytes_seen = 0;
  uint32_t sectors = ((imageLen - 1) / OTA_SECTOR) + 1;
  for (uint32_t i = 0; i < sectors; i++) {
    flash_erase_sector(&ota_flash, ota_slot_new + i * OTA_SECTOR);
  }
  Serial.print("OTA: writing slot 0x");
  Serial.println(ota_slot_new, HEX);
  return true;
}

// Stream a chunk to flash. The first OTA_HDR_SKIP bytes of the whole image are
// dropped (the slot start stays erased until the signature is stamped); every
// later byte is written at its own offset within the slot.
static bool ota_write(const uint8_t *data, uint32_t n) {
  if (ota_slot_new != OTA_SLOT_1 && ota_slot_new != OTA_SLOT_2) return false;
  uint32_t skip = 0;
  if (ota_bytes_seen < OTA_HDR_SKIP) {
    uint32_t remaining = OTA_HDR_SKIP - ota_bytes_seen;
    skip = (n < remaining) ? n : remaining;
  }
  if (n > skip) {
    uint32_t writeAt = ota_slot_new + ota_bytes_seen + skip;  // == slot + global offset
    if (flash_stream_write(&ota_flash, writeAt, n - skip, (uint8_t *)(data + skip)) < 0) {
      Serial.println("OTA: flash write failed");
      return false;
    }
  }
  ota_bytes_seen += n;
  return true;
}

// Re-read the written image from flash, reproduce the full-image byte sum (the
// 8 erased start bytes read as 0xFF, so subtract them and add the signature's
// own sum back), and compare. On a match, stamp the new slot valid and mark the
// old slot invalid. Returns false without stamping on any mismatch.
static bool ota_verify_and_commit(uint32_t expectedSum) {
  if (ota_slot_new != OTA_SLOT_1 && ota_slot_new != OTA_SLOT_2) return false;
  if (ota_bytes_seen != ota_image_len) {
    Serial.println("OTA: incomplete image");
    return false;
  }
  uint8_t buf[512];
  uint32_t sum = 0;
  uint32_t done = 0;
  while (done < ota_image_len) {
    uint32_t chunk = (ota_image_len - done < sizeof(buf)) ? (ota_image_len - done) : sizeof(buf);
    if (flash_stream_read(&ota_flash, ota_slot_new + done, chunk, buf) < 0) {
      Serial.println("OTA: flash read failed");
      return false;
    }
    for (uint32_t i = 0; i < chunk; i++) sum += (buf[i] & 0xFF);
    done += chunk;
  }
  sum -= (OTA_HDR_SKIP * 0xFF);
  sum += OTA_SIG_CHECKSUM;
  if (sum != expectedSum) {
    Serial.print("OTA: checksum mismatch, got 0x");
    Serial.print(sum, HEX);
    Serial.print(" expected 0x");
    Serial.println(expectedSum, HEX);
    return false;
  }
  flash_write_word(&ota_flash, ota_slot_new + 0, OTA_SIG_VALID);
  flash_write_word(&ota_flash, ota_slot_new + 4, OTA_SIG_VALID2);
  uint32_t v1 = 0, v2 = 0;
  flash_read_word(&ota_flash, ota_slot_new + 0, &v1);
  flash_read_word(&ota_flash, ota_slot_new + 4, &v2);
  if (v1 != OTA_SIG_VALID || v2 != OTA_SIG_VALID2) {
    Serial.println("OTA: signature write-back failed");
    return false;
  }
  flash_write_word(&ota_flash, ota_slot_old + 0, OTA_SIG_INVALID);
  Serial.println("OTA: committed");
  return true;
}

// Undo a failed attempt: make sure the half-written new slot is not valid and
// the old (still-good) slot stays valid.
static void ota_abort() {
  if (ota_slot_new == OTA_SLOT_1 || ota_slot_new == OTA_SLOT_2) {
    flash_write_word(&ota_flash, ota_slot_new + 0, OTA_SIG_INVALID);
  }
  if (ota_slot_old == OTA_SLOT_1 || ota_slot_old == OTA_SLOT_2) {
    flash_write_word(&ota_flash, ota_slot_old + 0, OTA_SIG_VALID);
  }
}

static void ota_reboot() {
  sys_reset();
}

#endif
