// Feature 7: writing and reading the frames that two boards exchange.
#include <unity.h>

#include <cstring>

#include "party_suites.h"
#include "wire_samples.h"

namespace {

using namespace wire;

void test_seat_frame_has_the_golden_bytes() {
  uint8_t out[pet::kFrameMax] = {};
  TEST_ASSERT_EQUAL_UINT32(49u, uint32_t(pet::encode(goldenSeat(), out, sizeof(out))));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenSeat, out, 49);
}

void test_table_frame_has_the_golden_bytes() {
  uint8_t out[pet::kFrameMax] = {};
  TEST_ASSERT_EQUAL_UINT32(176u, uint32_t(pet::encode(goldenTable(), out, sizeof(out))));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenTable, out, 176);
}

// A board keeps one TableFrame, and guests' frames arrive all the time.
void checkStillGoldenTable(const pet::TableFrame& t) {
  uint8_t out[pet::kFrameMax] = {};  // the encoder is checked above, so equal bytes mean equal fields
  TEST_ASSERT_EQUAL_UINT32(176u, uint32_t(pet::encode(t, out, sizeof(out))));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenTable, out, 176);
}

void test_seat_frame_is_read_field_by_field() {
  pet::TableFrame table = goldenTable();
  pet::SeatFrame f;
  TEST_ASSERT_EQUAL_UINT8(uint8_t(pet::FrameKind::Seat),
                          uint8_t(pet::decode(kGoldenSeat, sizeof(kGoldenSeat), kGuestMac, table, f)));
  TEST_ASSERT_EQUAL_HEX16(0x1234, f.head.seq);
  TEST_ASSERT_EQUAL_HEX32(0xA1B2C3D4u, f.head.table);
  TEST_ASSERT_EQUAL_HEX32(0x01020304u, f.head.from);
  TEST_ASSERT_EQUAL_HEX32(0xCAFEF00Du, f.to);
  TEST_ASSERT_TRUE(f.want == pet::SeatWant::Sit);
  TEST_ASSERT_EQUAL_UINT8(7, f.epoch);
  TEST_ASSERT_EQUAL_HEX8(0x21, f.newestRound);
  TEST_ASSERT_EQUAL_UINT8(3, f.gamesRev);

  TEST_ASSERT_EQUAL_STRING("MOSS", f.card.name);
  TEST_ASSERT_TRUE(f.card.stage == pet::Stage::Cobble);
  TEST_ASSERT_TRUE(f.card.favourite == pet::Food::Raindrop);
  TEST_ASSERT_TRUE(f.card.sick);
  TEST_ASSERT_EQUAL_UINT8(3, f.card.motif[3].colour);
  TEST_ASSERT_EQUAL_UINT8(5, f.card.motif[3].len);
  TEST_ASSERT_EQUAL_HEX8(0x7F, f.card.games);

  TEST_ASSERT_EQUAL_UINT8(5, f.live.wave());
  TEST_ASSERT_EQUAL_UINT8(10, f.live.glow());
  TEST_ASSERT_EQUAL_UINT8(9, f.live.supper);
  TEST_ASSERT_TRUE(f.live.brought() == pet::Dish::Raindrop);
  TEST_ASSERT_TRUE(f.live.thanks() == pet::ThankYou::Hop);
  TEST_ASSERT_EQUAL_UINT8(17, f.live.serves());
  TEST_ASSERT_EQUAL_UINT8(1, f.live.servedSeat());
  TEST_ASSERT_EQUAL_HEX8(0x03, f.live.servedMask);
  TEST_ASSERT_EQUAL_HEX8(0x21, f.live.round);
  TEST_ASSERT_TRUE(f.live.roundState() == pet::RoundState::Playing);
  TEST_ASSERT_TRUE(f.live.best());
  TEST_ASSERT_FALSE(f.live.choosing());
  TEST_ASSERT_TRUE(f.live.fedToday());
  TEST_ASSERT_EQUAL_UINT8(12, f.live.score);
  TEST_ASSERT_EQUAL_UINT8(5, f.live.proposal);
  checkStillGoldenTable(table);
}

void test_table_frame_is_read_field_by_field() {
  pet::TableFrame t = goldenTable();  // decode() is given the same object again and again: nothing old may stay
  t.goodbye = true;
  pet::SeatFrame seat = goldenSeat();
  TEST_ASSERT_TRUE(pet::decode(kGoldenTable, sizeof(kGoldenTable), kHostMac, t, seat) == pet::FrameKind::Table);
  TEST_ASSERT_FALSE(t.goodbye);
  TEST_ASSERT_TRUE(t.slowDance);
  TEST_ASSERT_EQUAL_UINT8(2, t.hostSeat);
  TEST_ASSERT_EQUAL_UINT8(1, t.guestsHeard);
  TEST_ASSERT_TRUE(t.phase == pet::PartyPhase::Playing);
  TEST_ASSERT_EQUAL_UINT16(300, t.left10ms);
  TEST_ASSERT_TRUE(t.game == pet::Game::Lamb);
  TEST_ASSERT_EQUAL_UINT8(1, t.proposer);
  TEST_ASSERT_TRUE(t.seats[1].state == pet::SeatState::Held);
  TEST_ASSERT_EQUAL_HEX32(0x55667788u, t.seats[1].nonce);
  TEST_ASSERT_EQUAL_STRING("MOSS", t.seats[2].card.name);
  TEST_ASSERT_TRUE(t.seats[3].state == pet::SeatState::Empty);
  TEST_ASSERT_EQUAL_STRING("", t.seats[3].card.name);
  checkStillGoldenTable(t);
  uint8_t again[pet::kFrameMax] = {};
  pet::encode(seat, again, sizeof(again));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenSeat, again, 49);  // the SEAT is left alone
}

void test_table_flags() {
  pet::TableFrame t = goldenTable();
  t.goodbye = true;
  uint8_t frame[pet::kFrameMax] = {};
  pet::encode(t, frame, sizeof(frame));
  TEST_ASSERT_EQUAL_HEX8(0x03, frame[5]);
  frame[5] = 0xFD;  // goodbye, no slow dance, and six flags of a later version
  pet::SeatFrame seat;
  TEST_ASSERT_TRUE(pet::decode(frame, 176, kHostMac, t, seat) == pet::FrameKind::Table);
  TEST_ASSERT_TRUE(t.goodbye);
  TEST_ASSERT_FALSE(t.slowDance);
}

void test_live_values_stay_in_their_own_bits() {
  pet::PartyLive live;
  live.setWave(15);
  live.setGlow(3);
  live.setWave(uint8_t(live.wave() + 1));  // a counter wraps and leaves its neighbour alone
  TEST_ASSERT_EQUAL_UINT8(0, live.wave());
  TEST_ASSERT_EQUAL_UINT8(3, live.glow());
  live.setServedSeat(5);
  live.setServes(31);
  live.setServes(uint8_t(live.serves() + 1));
  TEST_ASSERT_EQUAL_UINT8(0, live.serves());
  TEST_ASSERT_EQUAL_UINT8(5, live.servedSeat());
  live.setRoundState(pet::RoundState::Done);
  live.setBest(true);
  live.setChoosing(true);
  TEST_ASSERT_EQUAL_HEX8(0x34, live.playing);
  live.setBest(false);
  live.setRoundState(pet::RoundState::None);
  TEST_ASSERT_EQUAL_HEX8(0x20, live.playing);
}

void test_frame_sizes_and_too_small_buffers() {
  uint8_t out[300] = {};
  pet::TableFrame t = goldenTable();
  TEST_ASSERT_EQUAL_UINT32(176u, uint32_t(pet::encode(t, out, 176)));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encode(t, out, 175)));
  t.seatCount = 6;
  TEST_ASSERT_EQUAL_UINT32(248u, uint32_t(pet::encode(t, out, sizeof(out))));
  TEST_ASSERT_TRUE(kindOf(out, 248) == pet::FrameKind::Table);
  TEST_ASSERT_TRUE(kindOf(out, 247) == pet::FrameKind::Bad);
  t.seatCount = 7;  // a frame has room for 6 seats
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encode(t, out, sizeof(out))));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encode(goldenSeat(), out, 48)));
}

// Their 16-byte header is all that may be read: it stays the same in every later version.
void test_a_table_of_another_version_is_only_recognised() {
  uint8_t frame[176];
  std::memset(frame, 0xFF, sizeof(frame));
  std::memcpy(frame, kGoldenTable, 16);
  frame[3] = 2;
  pet::TableFrame t = goldenTable();
  pet::SeatFrame seat;
  TEST_ASSERT_TRUE(pet::decode(frame, sizeof(frame), kHostMac, t, seat) == pet::FrameKind::OtherVersionTable);
  TEST_ASSERT_EQUAL_HEX32(0xA1B2C3D4u, t.head.table);
  TEST_ASSERT_EQUAL_HEX32(0x01020304u, t.head.from);
  TEST_ASSERT_TRUE(t.seats[2].state == pet::SeatState::Empty);
  TEST_ASSERT_FALSE(t.goodbye);
  frame[5] = 0x01;  // its host goes home
  TEST_ASSERT_TRUE(pet::decode(frame, sizeof(frame), kHostMac, t, seat) == pet::FrameKind::OtherVersionTable);
  TEST_ASSERT_TRUE(t.goodbye);
  TEST_ASSERT_TRUE(kindOf(frame, 16) == pet::FrameKind::OtherVersionTable);
  TEST_ASSERT_TRUE(kindOf(frame, 15) == pet::FrameKind::Bad);
  frame[3] = 0;
  TEST_ASSERT_TRUE(kindOf(frame, 16) == pet::FrameKind::OtherVersionTable);
  frame[4] = 2;  // their guests do not count
  TEST_ASSERT_TRUE(kindOf(frame, sizeof(frame)) == pet::FrameKind::Bad);
  frame[4] = 1;
  std::memset(frame + 8, 0, 4);
  TEST_ASSERT_TRUE(kindOf(frame, sizeof(frame)) == pet::FrameKind::Bad);
}

// A friend with a newer form or game must not hide the whole table from older boards.
void test_unknown_stage_and_games_and_free_bits_are_no_error() {
  uint8_t frame[49];
  std::memcpy(frame, kGoldenSeat, sizeof(frame));
  frame[32] = 11;    // a form after Puddingstone
  frame[33] = 0xFC;  // free look bits only: cracker, not sick
  frame[39] = 0xC1;  // Leaves, an unknown eighth game and Lamb
  frame[42] = 0xF5;  // free bits above cracker and splash
  frame[46] = 0x82;  // free bit above Ready
  pet::TableFrame table;
  pet::SeatFrame f;
  TEST_ASSERT_TRUE(pet::decode(frame, sizeof(frame), kGuestMac, table, f) == pet::FrameKind::Seat);
  TEST_ASSERT_TRUE(f.card.stage == pet::Stage::Cobble);
  TEST_ASSERT_TRUE(f.card.favourite == pet::Food::Cracker);
  TEST_ASSERT_FALSE(f.card.sick);
  TEST_ASSERT_EQUAL_HEX8(0x41, f.card.games);
  TEST_ASSERT_EQUAL_HEX8(0x05, f.live.acts);
  TEST_ASSERT_EQUAL_HEX8(0x02, f.live.playing);
  frame[32] = 255;
  TEST_ASSERT_TRUE(pet::decode(frame, sizeof(frame), kGuestMac, table, f) == pet::FrameKind::Seat);
  TEST_ASSERT_TRUE(f.card.stage == pet::Stage::Cobble);
}

// The name another board shows when these letters arrive (NUL-padded); "?" when it drops the frame.
template <size_t kLen>
const char* nameFrom(const char (&letters)[kLen]) {
  static_assert(kLen <= 9, "8 letters at most");
  static pet::SeatFrame f;
  pet::TableFrame table;
  uint8_t frame[49];
  std::memcpy(frame, kGoldenSeat, sizeof(frame));
  std::memset(frame + 24, 0, 8);
  std::memcpy(frame + 24, letters, kLen - 1);
  return pet::decode(frame, sizeof(frame), kGuestMac, table, f) == pet::FrameKind::Seat ? f.card.name : "?";
}

void test_names_follow_the_rule_of_the_save() {
  TEST_ASSERT_EQUAL_STRING("Pebblets", nameFrom("Pebblets"));
  TEST_ASSERT_EQUAL_STRING("", nameFrom(""));
  TEST_ASSERT_EQUAL_STRING("", nameFrom("        "));  // only spaces: unnamed
  TEST_ASSERT_EQUAL_STRING("A B", nameFrom("  A B   "));
  TEST_ASSERT_EQUAL_STRING("?", nameFrom("MOSS2"));
  TEST_ASSERT_EQUAL_STRING("?", nameFrom("<b>"));
  TEST_ASSERT_EQUAL_STRING("?", nameFrom("MOS\xC3"));
  TEST_ASSERT_EQUAL_STRING("?", nameFrom("MO\0SS"));  // letters behind the end
}

void test_a_name_is_sent_trimmed_and_padded() {
  pet::SeatFrame f = goldenSeat();
  std::memcpy(f.card.name, " MOSS\0xy", 9);  // an older, longer name may lie behind the end
  uint8_t out[pet::kFrameMax] = {};
  pet::encode(f, out, sizeof(out));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenSeat, out, 49);
}

}  // namespace

void run_wire_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_seat_frame_has_the_golden_bytes);
  RUN_TEST(test_table_frame_has_the_golden_bytes);
  RUN_TEST(test_seat_frame_is_read_field_by_field);
  RUN_TEST(test_table_frame_is_read_field_by_field);
  RUN_TEST(test_table_flags);
  RUN_TEST(test_live_values_stay_in_their_own_bits);
  RUN_TEST(test_frame_sizes_and_too_small_buffers);
  RUN_TEST(test_a_table_of_another_version_is_only_recognised);
  RUN_TEST(test_unknown_stage_and_games_and_free_bits_are_no_error);
  RUN_TEST(test_names_follow_the_rule_of_the_save);
  RUN_TEST(test_a_name_is_sent_trimmed_and_padded);
}
