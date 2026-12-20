// Pure C++17 binary save record codec (PLAN.md 4.8). No Arduino or NVS headers.
// Record = 12B header ('PBLT' LE, schema, seq, totalLen) | explicit LE fields | 4B IEEE CRC32.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

namespace pet {

constexpr uint16_t kSaveSchema = 14;  // 13: ledger.lowSamples, Stage 9/10; 14: formsRaised, settings.momentYear/Mask
constexpr size_t kSaveMaxBytes = 512;

size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap);
bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq = nullptr);

// Lowercase hex of `n` bytes + NUL. Returns 2n, or 0 if `cap < 2n + 1` (never truncates) or input is empty.
size_t toHex(const uint8_t* in, size_t n, char* out, size_t cap);
// Hex (either case) -> bytes. ASCII whitespace is ignored anywhere. Returns the byte count, or 0 on
// null/empty input, a non-hex character, an odd nibble count or more than `cap` bytes.
size_t fromHex(const char* hex, uint8_t* out, size_t cap);

}  // namespace pet
