// Persistence (PLAN.md 4.8): pet record in NVS slots petA/petB, alternated, newest valid seq wins.
// Record = header 'PBLT', schema, seq, length | explicit little-endian fields | CRC32.
#pragma once
#include <cstddef>
#include <cstdint>

#include "known_friends.h"
#include "pals.h"
#include "pet.h"

namespace save {

enum class LoadResult : uint8_t { Ok, Empty, Corrupt };

void begin();
LoadResult load(pet::PetState& out);   // Corrupt: both slots bad, the bad blob is kept in `corrupt`
bool store(const pet::PetState& st);  // writes the older slot
void erase();                         // new pet, which knows no friends yet (keeps `corrupt`)
// base64 dump of the current record for `save dump`
size_t encode(const pet::PetState& st, uint8_t* buf, size_t cap);
bool decode(const uint8_t* buf, size_t len, pet::PetState& out);
uint32_t lastSeq();
// `past`: one line per Send-off (name, form, days), newest last, at most ~10 lines
void appendPast(const char* line);
size_t readPast(char* out, size_t cap);
// `pals` (friend visits): the pet's day of the last paid supper, apart from the pet record
bool loadPals(pet::Pals& out);        // false: nothing readable there, `out` says "no supper yet"
bool storePals(const pet::Pals& pals);
// `friends` (friend visits): the boards that have brought a keepsake
bool loadKnown(pet::KnownFriends& out);  // false: nothing readable there, `out` knows nobody
bool storeKnown(const pet::KnownFriends& known);
void forgetKnown();
// adds the adult forms named in `past` to the Forms collection (after a boot load or a phone restore)
void mergeJournalForms(pet::PetState& st);

}  // namespace save
