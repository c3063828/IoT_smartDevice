/*
 * secrets.h  –  Smart Home Energy & Wellness System
 * ===================================================
 * ADD "secrets.h" to your .gitignore – never commit this file.
 * Copy this into your sketch folder and fill in your values.
 */

#pragma once

// ── WiFi ────────────────────────────────────────────────────
#define SECRET_SSID  "VodafoneMobileWiFi-35E809_2.4G"
#define SECRET_PASS  "2mQ4Q2J972ET3m85"
///#define SECRET_SSID  "iPhone (2)"
//#define SECRET_PASS  "12345678"
// ── Login credentials (used on BOTH TFT screen and web) ─────
// Must be exactly 6 digits each.
#define USER_ID      "111111"   // 6-digit user ID
#define USER_PASS    "000000"   // 6-digit password

/*
 * SECURITY NOTES
 * 1. Never commit this file. Add to .gitignore.
 * 2. Web server uses HttpOnly session cookie (16-hex token).
 * 3. Plain HTTP – safe on private LAN only.
 * 4. Both TFT and web share the same credentials + lockout.
 * 5. Change USER_ID and USER_PASS before first deployment.
 */
