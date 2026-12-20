#include <unity.h>

#include <cstdio>
#include <cstring>

#include "../pet_test_helpers.h"
#include "core_suites.h"
#include "pet_save.h"

namespace {

uint32_t testCrc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

void test_save_roundtrip_all_schema11_fields() {
  pet::PetState src;
  src.stage = pet::Stage::Skimmer;
  std::snprintf(src.name, sizeof(src.name), "MOSSY");
  src.full = 61;
  src.joy = 72;
  src.clean = 83;
  src.energy = 44;
  src.health = 91;
  src.bond = 140;
  src.sleep = pet::Sleep::Bed;
  src.sick = true;
  src.teaGiven = true;
  src.groggy = true;
  src.immunityMin = 321;
  src.lowCleanMin = 12;
  src.restMin = 19;
  src.idleMin = 7;
  src.mossTimer[0] = 45;
  src.mossTimer[1] = 110;
  src.snackAt[0] = 10;
  src.snackAt[1] = 50;
  src.snackAt[2] = 90;
  src.reviveActions = 2;
  src.reviveStartTick = 888;
  src.nuzzleToday = 3;
  src.bondToday = 9;
  src.bondDay = 14;
  for (int i = 0; i < 24; ++i) src.routine[i] = uint8_t(i * 3);
  src.accFull = 11;
  src.accJoy = 13;
  src.accEnergy = 17;
  src.accHealth = 19;
  src.calls[2] = {true, true, false, 3, 42};
  src.ledger = {25, 3, 1920, 30};
  src.lastSimEpoch = 1797100000u;
  src.tick = 20480u;
  src.stageLivedMin = 4321u;
  src.totalLivedMin = 19999u;
  src.rngState = 0x123456789ABCDEF0ULL;
  src.rngInc = 0x0FEDCBA987654321ULL;
  src.motifSeed = 0xCAFEBABEu;
  src.sendOffAskAtMin = 7200u;
  src.inheritedMotif = 0x01A7u;
  for (int i = 0; i < 5; ++i) src.traits[i] = uint8_t(35 + i * 12);
  src.adultForm = pet::Stage::Skimmer;
  src.inheritedTrait = 2;
  src.dormantMin = 55;
  src.wanderedOff = true;
  src.souvenirs = 0x00B5u;
  src.exerciseToday = 2;
  src.liftBest = 3;
  src.danceBest = 11;
  src.dripBest = 27;
  src.skipBest = 12;
  src.lambBest = 4;
  src.hatchEpoch = 1797000000u;
  src.dew = 432;
  src.dewToday = 18;
  src.riverBerry = 6;
  src.roomTheme = 2;
  src.ownedThemes = 0x07;
  src.bedStyle = 2;
  src.ownedBeds = 0x07;
  src.weatherSeenMask = 0x15;
  src.seasonSeenMask = 0x0B;
  src.settings.clock = pet::ClockState::Known;
  src.settings.tzOffsetSec = 7200;
  src.settings.quietStartMin = 21 * 60;
  src.settings.quietEndMin = 6 * 60 + 30;
  src.settings.paused = true;
  src.settings.zoneHours = 2;
  src.settings.euSummer = false;
  src.settings.rotateMode = 2;

  uint8_t buf[pet::kSaveMaxBytes] = {};
  size_t len = pet::encodeSave(src, 77u, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(len));

  pet::PetState dst;
  uint32_t seqOut = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, dst, &seqOut));
  TEST_ASSERT_EQUAL_UINT32(77u, seqOut);
  TEST_ASSERT_TRUE(th::sameState(src, dst));
}

void test_save_rejects_corrupt_crc_magic_schema_and_small_cap() {
  pet::PetState src;
  uint8_t tiny[10] = {};
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encodeSave(src, 1u, tiny, sizeof(tiny))));

  uint8_t buf[pet::kSaveMaxBytes] = {};
  size_t len = pet::encodeSave(src, 5u, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(len));

  pet::PetState out;
  // Bit flip in payload must fail CRC32
  buf[20] ^= 0x01;
  TEST_ASSERT_FALSE(pet::decodeSave(buf, len, out));
  buf[20] ^= 0x01;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, out));

  // Future schema (> kSaveSchema) must fail cleanly
  uint8_t badSchema[pet::kSaveMaxBytes] = {};
  std::memcpy(badSchema, buf, len);
  badSchema[4] = 99;
  badSchema[5] = 0;
  uint32_t crc = testCrc32(badSchema, len - 4);
  badSchema[len - 4] = uint8_t(crc);
  badSchema[len - 3] = uint8_t(crc >> 8);
  badSchema[len - 2] = uint8_t(crc >> 16);
  badSchema[len - 1] = uint8_t(crc >> 24);
  TEST_ASSERT_FALSE(pet::decodeSave(badSchema, len, out));
}

void test_save_migrates_schema1_record_preserving_newer_defaults() {
  pet::PetState src;
  src.full = 55;
  src.joy = 66;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 9u, fullBuf, sizeof(fullBuf));
  // Schema 2..12 added: 2B (s2) + 5B (s3) + 2B (s4) + 5B (s5) + 3B (s6) + 4B (s7) + 7B (s8) + 1B (s9) + 1B (s10) + 4B (s11)
  // + 1B (s12) = 35 bytes
  const size_t s1Len = fullLen - 35;
  uint8_t s1Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s1Buf, fullBuf, s1Len - 4);
  s1Buf[4] = 1;  // schema = 1
  s1Buf[5] = 0;
  s1Buf[10] = uint8_t(s1Len);
  s1Buf[11] = uint8_t(s1Len >> 8);
  uint32_t crc = testCrc32(s1Buf, s1Len - 4);
  s1Buf[s1Len - 4] = uint8_t(crc);
  s1Buf[s1Len - 3] = uint8_t(crc >> 8);
  s1Buf[s1Len - 2] = uint8_t(crc >> 16);
  s1Buf[s1Len - 1] = uint8_t(crc >> 24);

  pet::PetState migrated;
  migrated.dew = 999;  // ensure decode resets to PetState defaults for schema >= 2 fields
  uint32_t seq = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(s1Buf, s1Len, migrated, &seq));
  TEST_ASSERT_EQUAL_UINT32(9u, seq);
  TEST_ASSERT_EQUAL_UINT8(55, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(66, migrated.joy);
  TEST_ASSERT_EQUAL_UINT16(0, migrated.dew);
  TEST_ASSERT_EQUAL_UINT8(1, migrated.ownedThemes);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.settings.rotateMode);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.skipBest);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(1, migrated.ownedBeds);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.seasonSeenMask);
  TEST_ASSERT_EQUAL_UINT8(50, migrated.traits[0]);
}

void test_save_migrates_schema9_record_to_schema10() {
  pet::PetState src;
  src.full = 73;
  src.dripBest = 19;
  src.skipBest = 14;
  src.dew = 88;
  src.settings.rotateMode = 2;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 42u, fullBuf, sizeof(fullBuf));
  // Schema 10..12 added 1B (skipBest) + 4B (bedStyle, ownedBeds, weatherSeenMask, seasonSeenMask) + 1B (lambBest)
  const size_t s9Len = fullLen - 6;
  uint8_t s9Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s9Buf, fullBuf, s9Len - 4);
  s9Buf[4] = 9;  // schema = 9
  s9Buf[5] = 0;
  s9Buf[10] = uint8_t(s9Len);
  s9Buf[11] = uint8_t(s9Len >> 8);
  uint32_t crc = testCrc32(s9Buf, s9Len - 4);
  s9Buf[s9Len - 4] = uint8_t(crc);
  s9Buf[s9Len - 3] = uint8_t(crc >> 8);
  s9Buf[s9Len - 2] = uint8_t(crc >> 16);
  s9Buf[s9Len - 1] = uint8_t(crc >> 24);

  pet::PetState migrated;
  migrated.skipBest = 99;
  uint32_t seq = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(s9Buf, s9Len, migrated, &seq));
  TEST_ASSERT_EQUAL_UINT32(42u, seq);
  TEST_ASSERT_EQUAL_UINT8(73, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(19, migrated.dripBest);
  TEST_ASSERT_EQUAL_UINT16(88, migrated.dew);
  TEST_ASSERT_EQUAL_UINT8(2, migrated.settings.rotateMode);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.skipBest);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(1, migrated.ownedBeds);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.seasonSeenMask);
}

void test_save_migrates_schema10_record_to_schema11() {
  pet::PetState src;
  src.full = 73;
  src.skipBest = 14;
  src.dew = 88;
  src.bedStyle = 2;
  src.ownedBeds = 0x07;
  src.weatherSeenMask = 0x1F;
  src.seasonSeenMask = 0x0F;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 43u, fullBuf, sizeof(fullBuf));
  // Schema 11..12 added 4 bytes (bedStyle, ownedBeds, weatherSeenMask, seasonSeenMask) + 1 (lambBest)
  const size_t s10Len = fullLen - 5;
  uint8_t s10Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s10Buf, fullBuf, s10Len - 4);
  s10Buf[4] = 10;  // schema = 10
  s10Buf[5] = 0;
  s10Buf[10] = uint8_t(s10Len);
  s10Buf[11] = uint8_t(s10Len >> 8);
  uint32_t crc = testCrc32(s10Buf, s10Len - 4);
  s10Buf[s10Len - 4] = uint8_t(crc);
  s10Buf[s10Len - 3] = uint8_t(crc >> 8);
  s10Buf[s10Len - 2] = uint8_t(crc >> 16);
  s10Buf[s10Len - 1] = uint8_t(crc >> 24);

  pet::PetState migrated;
  migrated.bedStyle = 2;
  migrated.ownedBeds = 0x07;
  migrated.weatherSeenMask = 0x1F;
  migrated.seasonSeenMask = 0x0F;
  uint32_t seq = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(s10Buf, s10Len, migrated, &seq));
  TEST_ASSERT_EQUAL_UINT32(43u, seq);
  TEST_ASSERT_EQUAL_UINT8(73, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(14, migrated.skipBest);
  TEST_ASSERT_EQUAL_UINT16(88, migrated.dew);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(1, migrated.ownedBeds);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.seasonSeenMask);
}

// Schema 12 added lambBest (1 byte): an 11 record loads with the Lamb Crossing best at 0.
void test_save_migrates_schema11_record_to_schema12() {
  pet::PetState src;
  src.full = 61;
  src.ownedBeds = 0x05;
  src.lambBest = 7;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 44u, fullBuf, sizeof(fullBuf));
  const size_t s11Len = fullLen - 1;
  uint8_t s11Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s11Buf, fullBuf, s11Len - 4);
  s11Buf[4] = 11;
  s11Buf[5] = 0;
  s11Buf[10] = uint8_t(s11Len);
  s11Buf[11] = uint8_t(s11Len >> 8);
  uint32_t crc = testCrc32(s11Buf, s11Len - 4);
  for (int i = 0; i < 4; ++i) s11Buf[s11Len - 4 + i] = uint8_t(crc >> (8 * i));
  pet::PetState migrated;
  migrated.lambBest = 9;
  TEST_ASSERT_TRUE(pet::decodeSave(s11Buf, s11Len, migrated, nullptr));
  TEST_ASSERT_EQUAL_UINT8(61, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(0x05, migrated.ownedBeds);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.lambBest);
}

void test_save_roundtrip_teen_stage() {
  TEST_ASSERT_EQUAL_UINT8(8, uint8_t(pet::Stage::Teen));
  TEST_ASSERT_EQUAL_UINT16(14, pet::kSaveSchema);
  pet::PetState src;
  src.stage = pet::Stage::Teen;
  src.stageLivedMin = 1234u;
  uint8_t buf[pet::kSaveMaxBytes] = {};
  size_t len = pet::encodeSave(src, 11u, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(len));
  pet::PetState dst;
  uint32_t seqOut = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, dst, &seqOut));
  TEST_ASSERT_EQUAL_UINT32(11u, seqOut);
  TEST_ASSERT_EQUAL(pet::Stage::Teen, dst.stage);
  TEST_ASSERT_TRUE(th::sameState(src, dst));
}

// Schema 13 adds ledger.lowSamples (2 bytes): a schema-12 record loads with it at 0; Glint and Puddingstone round-trip.
void test_save_schema13_new_forms_and_schema12_record() {
  TEST_ASSERT_EQUAL_UINT8(9, uint8_t(pet::Stage::Glint));
  TEST_ASSERT_EQUAL_UINT8(10, uint8_t(pet::Stage::Puddingstone));
  for (pet::Stage st : {pet::Stage::Glint, pet::Stage::Puddingstone}) {
    pet::PetState src;
    src.stage = pet::Stage::Elder;
    src.adultForm = st;
    uint8_t buf[pet::kSaveMaxBytes] = {};
    size_t len = pet::encodeSave(src, 7u, buf, sizeof(buf));
    pet::PetState dst;
    TEST_ASSERT_TRUE(pet::decodeSave(buf, len, dst, nullptr));
    TEST_ASSERT_EQUAL(st, dst.adultForm);
    TEST_ASSERT_TRUE(th::sameState(src, dst));
  }
  pet::PetState src;
  src.full = 66;
  src.lambBest = 5;
  src.ledger.lowSamples = 7;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 45u, fullBuf, sizeof(fullBuf));
  const size_t s12Len = fullLen - 2 - 4;  // schema 13 then 14 (4 bytes) appended later
  uint8_t s12Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s12Buf, fullBuf, s12Len - 4);
  s12Buf[4] = 12;
  s12Buf[5] = 0;
  s12Buf[10] = uint8_t(s12Len);
  s12Buf[11] = uint8_t(s12Len >> 8);
  uint32_t crc = testCrc32(s12Buf, s12Len - 4);
  for (int i = 0; i < 4; ++i) s12Buf[s12Len - 4 + i] = uint8_t(crc >> (8 * i));
  pet::PetState migrated;
  migrated.ledger.lowSamples = 99;
  TEST_ASSERT_TRUE(pet::decodeSave(s12Buf, s12Len, migrated, nullptr));
  TEST_ASSERT_EQUAL_UINT8(66, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(5, migrated.lambBest);
  TEST_ASSERT_EQUAL_UINT16(0, migrated.ledger.lowSamples);
}

// Schema 14: the Forms collection and the calendar moments' year/mask; a schema-13 record loads with them
// empty, and sanitize puts the current adult into the collection.
void test_save_schema14_forms_moments_and_schema13_record() {
  pet::PetState src;
  src.stage = pet::Stage::Glint;
  src.adultForm = pet::Stage::Glint;
  src.formsRaised = 0x2A;
  src.settings.momentYear = 2026;
  src.settings.momentMask = 0x05;
  src.ledger.lowSamples = 3;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 9u, fullBuf, sizeof(fullBuf));
  pet::PetState dst;
  TEST_ASSERT_TRUE(pet::decodeSave(fullBuf, fullLen, dst, nullptr));
  TEST_ASSERT_TRUE(th::sameState(src, dst));
  const size_t s13Len = fullLen - 4;
  uint8_t s13Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s13Buf, fullBuf, s13Len - 4);
  s13Buf[4] = 13;
  s13Buf[5] = 0;
  s13Buf[10] = uint8_t(s13Len);
  s13Buf[11] = uint8_t(s13Len >> 8);
  uint32_t crc = testCrc32(s13Buf, s13Len - 4);
  for (int i = 0; i < 4; ++i) s13Buf[s13Len - 4 + i] = uint8_t(crc >> (8 * i));
  pet::PetState migrated;
  migrated.formsRaised = 0xFF;
  migrated.settings.momentMask = 0xFF;
  TEST_ASSERT_TRUE(pet::decodeSave(s13Buf, s13Len, migrated, nullptr));
  TEST_ASSERT_EQUAL_UINT16(3, migrated.ledger.lowSamples);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.formsRaised);
  TEST_ASSERT_EQUAL_UINT16(0, migrated.settings.momentYear);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.settings.momentMask);
  pet::sanitize(migrated);
  TEST_ASSERT_EQUAL_UINT8(1u << 3, migrated.formsRaised);  // Glint
  migrated.formsRaised = 0xFF;
  migrated.settings.momentMask = 0xFF;
  pet::sanitize(migrated);
  TEST_ASSERT_EQUAL_UINT8(0xBF, migrated.formsRaised);  // six forms + the paid flag; bit 6 dropped
  TEST_ASSERT_EQUAL_UINT8(0x3F, migrated.settings.momentMask);
  migrated.stage = pet::Stage::Elder;  // an Elder's adult form counts
  migrated.adultForm = pet::Stage::Cobble;
  migrated.formsRaised = 0;
  pet::sanitize(migrated);
  TEST_ASSERT_EQUAL_UINT8(1u << 5, migrated.formsRaised);
}

}  // namespace

void run_save_codec_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_save_roundtrip_all_schema11_fields);
  RUN_TEST(test_save_rejects_corrupt_crc_magic_schema_and_small_cap);
  RUN_TEST(test_save_migrates_schema1_record_preserving_newer_defaults);
  RUN_TEST(test_save_migrates_schema9_record_to_schema10);
  RUN_TEST(test_save_migrates_schema10_record_to_schema11);
  RUN_TEST(test_save_migrates_schema11_record_to_schema12);
  RUN_TEST(test_save_roundtrip_teen_stage);
  RUN_TEST(test_save_schema13_new_forms_and_schema12_record);
  RUN_TEST(test_save_schema14_forms_moments_and_schema13_record);
}
