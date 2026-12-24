// Feature 4 (phone portal): hex codec, sanitize() and Pet::restoreState().
#include <unity.h>

#include "name_rules.h"

#include <cstdio>
#include <cstring>

#include "../pet_test_helpers.h"
#include "core_suites.h"
#include "pet_save.h"

namespace {

constexpr uint32_t kNow = 1800000000u;  // 2027-01-15

void test_hex_roundtrip_through_decode_save() {
  pet::PetState src;
  src.stage = pet::Stage::Cobble;
  std::snprintf(src.name, sizeof(src.name), "MOSS");
  src.dew = 321;
  uint8_t bin[pet::kSaveMaxBytes] = {};
  size_t n = pet::encodeSave(src, 7u, bin, sizeof(bin));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(n));
  char hex[pet::kSaveMaxBytes * 2 + 1] = {};
  TEST_ASSERT_EQUAL_UINT32(uint32_t(2 * n), uint32_t(pet::toHex(bin, n, hex, sizeof(hex))));
  TEST_ASSERT_EQUAL_UINT32(uint32_t(2 * n), uint32_t(std::strlen(hex)));
  TEST_ASSERT_EQUAL_STRING_LEN("50424c54", hex, 8);  // 'PBLT', lowercase
  uint8_t back[pet::kSaveMaxBytes] = {};
  TEST_ASSERT_EQUAL_UINT32(uint32_t(n), uint32_t(pet::fromHex(hex, back, sizeof(back))));
  pet::PetState dst;
  TEST_ASSERT_TRUE(pet::decodeSave(back, n, dst));
  TEST_ASSERT_TRUE(th::sameState(src, dst));
}

void test_to_hex_cap_boundaries() {
  const uint8_t in[3] = {0x00, 0xAB, 0xFF};
  char out[8] = {};
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::toHex(in, 3, out, 6)));  // 2n: no room for NUL
  TEST_ASSERT_EQUAL_UINT32(6u, uint32_t(pet::toHex(in, 3, out, 7)));  // 2n + 1
  TEST_ASSERT_EQUAL_STRING("00abff", out);
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::toHex(in, 0, out, sizeof(out))));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::toHex(nullptr, 3, out, sizeof(out))));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::toHex(in, 3, out, 0)));
}

void test_from_hex_whitespace_case_and_rejects() {
  uint8_t out[4] = {};
  TEST_ASSERT_EQUAL_UINT32(3u, uint32_t(pet::fromHex(" 0A\r\nb\tC ff\n", out, sizeof(out))));
  TEST_ASSERT_EQUAL_HEX8(0x0A, out[0]);
  TEST_ASSERT_EQUAL_HEX8(0xBC, out[1]);  // whitespace between the two nibbles of a byte
  TEST_ASSERT_EQUAL_HEX8(0xFF, out[2]);
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex("", out, sizeof(out))));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex("  \n", out, sizeof(out))));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex("abc", out, sizeof(out))));     // odd nibbles
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex("zz", out, sizeof(out))));      // non-hex
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex("0102030405", out, 4)));        // overflow
  TEST_ASSERT_EQUAL_UINT32(4u, uint32_t(pet::fromHex("01020304", out, 4)));          // exact fit
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::fromHex(nullptr, out, sizeof(out))));
}

void test_sanitize_name_keeps_padding_and_strips_specials() {
  pet::PetState s;
  std::memset(s.name, 0, sizeof(s.name));
  std::memcpy(s.name, "AB", 2);
  pet::sanitize(s);
  TEST_ASSERT_EQUAL_STRING("AB", s.name);
  for (size_t i = 2; i < sizeof(s.name); ++i) TEST_ASSERT_EQUAL_INT8(0, s.name[i]);

  const char evil[9] = {'<', 'b', '>', '&', '"', '\'', char(0x01), char(0xC3), 'Z'};
  std::memcpy(s.name, evil, sizeof(evil));
  pet::sanitize(s);
  TEST_ASSERT_EQUAL_STRING(" b      ", s.name);  // last byte forced to NUL, the rest made safe

  std::snprintf(s.name, sizeof(s.name), "R2 D2");
  pet::sanitize(s);
  TEST_ASSERT_EQUAL_STRING("R  D ", s.name);  // digits are not part of the device alphabet
}

void test_sanitize_clamps_ranges_and_masks() {
  pet::PetState s;
  s.stage = pet::Stage::Elder;
  s.adultForm = pet::Stage::Teen;
  s.full = 250; s.joy = 101; s.clean = 200; s.energy = 255; s.health = 180;
  s.traits[0] = 255; s.traits[4] = 101;
  s.inheritedTrait = 9;
  s.sleep = static_cast<pet::Sleep>(7);
  s.dew = 60000; s.riverBerry = 40; s.souvenirs = 0xFFFF;
  s.ownedThemes = 0xF0; s.roomTheme = 2;   // not owned -> Dusk
  s.ownedBeds = 0xFE; s.bedStyle = 7;      // out of range -> Moss Bed
  s.seasonSeenMask = 0xFF; s.weatherSeenMask = 0xFF;
  s.settings.rotateMode = 5; s.settings.quietStartMin = 5000; s.settings.zoneHours = 40;
  s.settings.clock = static_cast<pet::ClockState>(9);
  s.rngInc = 42;
  pet::sanitize(s);
  TEST_ASSERT_EQUAL_UINT64(43u, s.rngInc);
  TEST_ASSERT_EQUAL(pet::Stage::Elder, s.stage);
  TEST_ASSERT_EQUAL(pet::Stage::Brightstone, s.adultForm);
  TEST_ASSERT_EQUAL_UINT8(100, s.full);
  TEST_ASSERT_EQUAL_UINT8(100, s.joy);
  TEST_ASSERT_EQUAL_UINT8(100, s.energy);
  TEST_ASSERT_EQUAL_UINT8(100, s.traits[0]);
  TEST_ASSERT_EQUAL_UINT8(100, s.traits[4]);
  TEST_ASSERT_EQUAL_UINT8(5, s.inheritedTrait);
  TEST_ASSERT_EQUAL(pet::Sleep::Awake, s.sleep);
  TEST_ASSERT_EQUAL_UINT16(9999, s.dew);
  TEST_ASSERT_EQUAL_UINT8(pet::rules::kBerryMax, s.riverBerry);
  TEST_ASSERT_EQUAL_HEX16(0x03FF, s.souvenirs);  // 10 souvenirs
  TEST_ASSERT_EQUAL_HEX8(0x01, s.ownedThemes);
  TEST_ASSERT_EQUAL_UINT8(0, s.roomTheme);
  TEST_ASSERT_EQUAL_HEX8(0x0F, s.ownedBeds);  // 4 beds
  TEST_ASSERT_EQUAL_UINT8(0, s.bedStyle);
  TEST_ASSERT_EQUAL_HEX8(0x0F, s.seasonSeenMask);
  TEST_ASSERT_EQUAL_HEX8(0x1F, s.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(2, s.settings.rotateMode);
  TEST_ASSERT_EQUAL_UINT16(19 * 60, s.settings.quietStartMin);
  TEST_ASSERT_EQUAL_INT8(1, s.settings.zoneHours);
  TEST_ASSERT_EQUAL(pet::ClockState::None, s.settings.clock);
}

void test_sanitize_leaves_valid_state_untouched() {
  pet::PetState s;
  s.stage = pet::Stage::Elder;
  s.adultForm = pet::Stage::Driftle;
  std::snprintf(s.name, sizeof(s.name), "PIP");
  s.ownedBeds = 0x05; s.bedStyle = 2;
  s.ownedThemes = 0x0B; s.roomTheme = 3;
  s.formsRaised = 0x05;  // holds Driftle (bit 2), the current Elder's adult form
  s.settings.momentYear = 2026; s.settings.momentMask = 0x21;
  pet::PetState before = s;
  pet::sanitize(s);
  TEST_ASSERT_TRUE(th::sameState(before, s));
}

void test_restore_rejects_bad_stage_and_zero_clock_atomically() {
  pet::Pet p;
  std::snprintf(p.s.name, sizeof(p.s.name), "LIVE");
  p.s.stage = pet::Stage::Child;
  pet::PetState before = p.s;
  pet::PetState bad;
  bad.stage = static_cast<pet::Stage>(pet::kStageCount);
  TEST_ASSERT_FALSE(p.restoreState(bad, kNow));
  TEST_ASSERT_TRUE(th::sameState(before, p.s));
  pet::PetState good;
  good.stage = pet::Stage::Teen;
  TEST_ASSERT_FALSE(p.restoreState(good, 0u));
  TEST_ASSERT_TRUE(th::sameState(before, p.s));
}

void test_restore_keeps_board_settings_and_rebases_time() {
  pet::Pet p;
  p.s.settings.clock = pet::ClockState::Known;
  p.s.settings.zoneHours = -5;
  p.s.settings.euSummer = false;
  p.s.settings.rotateMode = 1;
  p.s.settings.paused = false;
  p.s.settings.quietStartMin = 21 * 60;
  p.s.settings.quietEndMin = 6 * 60;
  p.setScreenOn(true);
  const pet::Settings board = p.s.settings;
  pet::PetState loaded;
  loaded.stage = pet::Stage::Skimmer;
  std::snprintf(loaded.name, sizeof(loaded.name), "RIVER");
  loaded.lastSimEpoch = kNow - 30u * 86400u;  // a month-old backup
  loaded.settings.clock = pet::ClockState::None;
  loaded.settings.zoneHours = 9;
  loaded.settings.paused = true;
  loaded.settings.rotateMode = 2;
  loaded.settings.euSummer = true;
  loaded.settings.quietStartMin = 18 * 60;
  loaded.settings.quietEndMin = 9 * 60;
  loaded.full = 240;
  TEST_ASSERT_TRUE(p.restoreState(loaded, kNow));
  TEST_ASSERT_EQUAL(pet::Stage::Skimmer, p.s.stage);
  TEST_ASSERT_EQUAL_STRING("RIVER", p.s.name);
  TEST_ASSERT_EQUAL_UINT8(100, p.s.full);
  TEST_ASSERT_EQUAL_UINT32(kNow, p.s.lastSimEpoch);
  TEST_ASSERT_EQUAL(pet::ClockState::Known, p.s.settings.clock);
  TEST_ASSERT_EQUAL_INT8(-5, p.s.settings.zoneHours);
  TEST_ASSERT_FALSE(p.s.settings.paused);
  TEST_ASSERT_EQUAL_UINT8(1, p.s.settings.rotateMode);
  TEST_ASSERT_FALSE(p.s.settings.euSummer);
  TEST_ASSERT_EQUAL_UINT16(board.quietStartMin, p.s.settings.quietStartMin);
  TEST_ASSERT_EQUAL_UINT16(board.quietEndMin, p.s.settings.quietEndMin);
  TEST_ASSERT_EQUAL_INT32(-5 * 3600, p.s.settings.tzOffsetSec);
  TEST_ASSERT_TRUE(p.screenOn());
  TEST_ASSERT_EQUAL_UINT32(0u, p.advanceTo(kNow + 30u));  // no catch-up shock
}

void test_restore_future_backup_epoch_does_not_freeze_sim() {
  pet::Pet p;
  pet::PetState loaded;
  loaded.stage = pet::Stage::Child;
  loaded.lastSimEpoch = kNow + 400u * 86400u;  // backup from a board whose clock ran ahead
  TEST_ASSERT_TRUE(p.restoreState(loaded, kNow));
  TEST_ASSERT_EQUAL_UINT32(2u, p.advanceTo(kNow + 120u));
}

void test_restore_resets_ephemeral_daily_state() {
  pet::Pet p;
  p.s.stage = pet::Stage::Child;
  p.s.lastSimEpoch = kNow;
  for (int i = 0; i < 5; ++i) p.tossCatch();
  uint8_t joyCapped = p.s.joy;
  p.tossCatch();  // 6th toss today: no effect
  TEST_ASSERT_EQUAL_UINT8(joyCapped, p.s.joy);
  pet::PetState loaded = p.s;
  loaded.joy = 50;
  p.newSouvenir = 3;
  TEST_ASSERT_TRUE(p.restoreState(loaded, kNow));
  TEST_ASSERT_EQUAL_INT8(-1, p.newSouvenir);
  p.tossCatch();
  TEST_ASSERT_GREATER_THAN_UINT8(50, p.s.joy);
}

uint32_t crc32Of(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

void test_restore_accepts_older_schema_backup() {
  pet::PetState src;
  src.stage = pet::Stage::Cobble;
  std::snprintf(src.name, sizeof(src.name), "OLD");
  src.ownedBeds = 0x07;
  src.bedStyle = 2;
  uint8_t bin[pet::kSaveMaxBytes] = {};
  size_t n = pet::encodeSave(src, 3u, bin, sizeof(bin));
  // Re-stamp as schema 10: drop the 4 schema-11 bytes before the CRC, fix length + CRC.
  size_t len = n - 4;
  bin[4] = 10;
  bin[5] = 0;
  bin[10] = uint8_t(len);
  bin[11] = uint8_t(len >> 8);
  uint32_t crc = crc32Of(bin, len - 4);
  for (int i = 0; i < 4; ++i) bin[len - 4 + size_t(i)] = uint8_t(crc >> (8 * i));
  char hex[pet::kSaveMaxBytes * 2 + 1] = {};
  TEST_ASSERT_EQUAL_UINT32(uint32_t(2 * len), uint32_t(pet::toHex(bin, len, hex, sizeof(hex))));
  uint8_t back[pet::kSaveMaxBytes] = {};
  TEST_ASSERT_EQUAL_UINT32(uint32_t(len), uint32_t(pet::fromHex(hex, back, sizeof(back))));
  pet::PetState decoded;
  TEST_ASSERT_TRUE(pet::decodeSave(back, len, decoded));
  pet::Pet p;
  TEST_ASSERT_TRUE(p.restoreState(decoded, kNow));
  TEST_ASSERT_EQUAL(pet::Stage::Cobble, p.s.stage);
  TEST_ASSERT_EQUAL_UINT8(0, p.s.bedStyle);
  TEST_ASSERT_EQUAL_HEX8(0x01, p.s.ownedBeds);
}

void test_clean_typed_name() {
  char name[9] = "PIP";
  TEST_ASSERT_TRUE(pet::cleanName("  Moss  ", name));
  TEST_ASSERT_EQUAL_STRING("Moss", name);
  TEST_ASSERT_TRUE(pet::cleanName("AB CD EF", name));
  TEST_ASSERT_EQUAL_STRING("AB CD EF", name);
  for (const char* bad : {"", "   ", "ABCDEFGHI", "R2D2", "A<B", "Ren\xc3\xa9"}) {
    TEST_ASSERT_FALSE(pet::cleanName(bad, name));
    TEST_ASSERT_EQUAL_STRING("AB CD EF", name);
  }
}

}  // namespace

void run_restore_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_clean_typed_name);
  RUN_TEST(test_hex_roundtrip_through_decode_save);
  RUN_TEST(test_to_hex_cap_boundaries);
  RUN_TEST(test_from_hex_whitespace_case_and_rejects);
  RUN_TEST(test_sanitize_name_keeps_padding_and_strips_specials);
  RUN_TEST(test_sanitize_clamps_ranges_and_masks);
  RUN_TEST(test_sanitize_leaves_valid_state_untouched);
  RUN_TEST(test_restore_rejects_bad_stage_and_zero_clock_atomically);
  RUN_TEST(test_restore_keeps_board_settings_and_rebases_time);
  RUN_TEST(test_restore_future_backup_epoch_does_not_freeze_sim);
  RUN_TEST(test_restore_resets_ephemeral_daily_state);
  RUN_TEST(test_restore_accepts_older_schema_backup);
}
