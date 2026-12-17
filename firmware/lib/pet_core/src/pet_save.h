// Pure C++17 binary save record codec (PLAN.md 4.8). No Arduino or NVS headers.
// Record = 12B header ('PBLT' LE, schema, seq, totalLen) | explicit LE fields | 4B IEEE CRC32.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

namespace pet {

constexpr uint16_t kSaveSchema = 11;
constexpr size_t kSaveMaxBytes = 512;

size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap);
bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq = nullptr);

}  // namespace pet
