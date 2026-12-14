#ifndef SECRETS_H
#define SECRETS_H

// ---------------------------------------------------------------------------
// Station (client) mode credentials  -- OPTIONAL
// ---------------------------------------------------------------------------
// Copy this file to "Secrets.h" (which is git-ignored) and fill in your home
// WiFi login to make the board JOIN your network instead of broadcasting its
// own access point.
//
//   - Leave STA_SSID empty ("")  -> board keeps the default AP-broadcast mode.
//   - Fill STA_SSID / STA_PASS   -> board joins your WiFi (STA mode), and
//                                   falls back to AP mode if it can't connect.
//
// SECURITY: a firmware image built WITH real credentials stores the password
// in plaintext inside the .bin (anyone can `strings` it out). Never commit or
// share such a binary. The default build name bin/km0_km4_image2.bin is
// git-ignored for exactly this reason.
// ---------------------------------------------------------------------------

#define STA_SSID ""           // your home WiFi name
#define STA_PASS ""           // your home WiFi password
#define STA_HOSTNAME "bw16"   // mDNS service name advertised on the LAN

#endif
