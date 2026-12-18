// Pairing-key text forms for the phone portal (Feature 5b): Crockford base32 and the QR payloads.
#pragma once

#include <cstddef>
#include <cstdint>

#include "seal.h"

namespace pet {

constexpr size_t kPairKeyChars = kPairKeyBytes * 8 / 5;  // 16

// 10 bytes -> 16 Crockford base32 characters (0-9 A-Z without I L O U) + NUL.
void encodePairKey(const uint8_t key[kPairKeyBytes], char out[kPairKeyChars + 1]);

// Typed key -> bytes. Case-insensitive; spaces and dashes ignored; O->0, I/L->1. False unless exactly
// 16 valid characters.
bool decodePairKey(const char* text, uint8_t key[kPairKeyBytes]);

// "http://<ip>/#<key>" (the fragment never leaves the phone). Returns false if it does not fit.
bool portalUrl(const char* ip, const char* keyText, char* out, size_t cap);

// WiFi-join QR text "WIFI:T:WPA;S:<ssid>;P:<pass>;;" with \ ; , : " escaped. False if it does not fit.
bool wifiJoinText(const char* ssid, const char* pass, char* out, size_t cap);

}  // namespace pet
