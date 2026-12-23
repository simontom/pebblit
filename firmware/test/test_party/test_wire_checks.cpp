// Feature 7: what decode() lets through. One bad field drops the whole frame.
#include <unity.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

#include "party_suites.h"
#include "wire_samples.h"

namespace {

using namespace wire;

pet::FrameKind sentKind(const pet::TableFrame& t) {
  uint8_t frame[pet::kFrameMax] = {};
  return kindOf(frame, pet::encode(t, frame, sizeof(frame)));
}

// One byte of a good frame is changed: does the frame still count?
struct Poke {
  size_t at;
  uint8_t value;
  bool ok;
};

template <size_t kLen, size_t kPokes>
void checkPokes(const uint8_t (&good)[kLen], const Poke (&pokes)[kPokes]) {
  const pet::FrameKind kind = kindOf(good, kLen);
  TEST_ASSERT_TRUE(kind != pet::FrameKind::Bad);
  for (const Poke& poke : pokes) {
    uint8_t frame[kLen];
    std::memcpy(frame, good, kLen);
    frame[poke.at] = poke.value;
    char what[32];
    std::snprintf(what, sizeof(what), "byte %u = 0x%02X", unsigned(poke.at), unsigned(poke.value));
    TEST_ASSERT_TRUE_MESSAGE(kindOf(frame, kLen) == (poke.ok ? kind : pet::FrameKind::Bad), what);
  }
}

template <size_t kLen>
pet::FrameKind kindWithZeros(const uint8_t (&good)[kLen], size_t at, size_t count) {
  uint8_t frame[kLen];
  std::memcpy(frame, good, kLen);
  std::memset(frame + at, 0, count);
  return kindOf(frame, kLen);
}

void test_table_frame_limits() {
  TEST_ASSERT_TRUE(kindOf(kGoldenTable, 31) == pet::FrameKind::Bad);
  TEST_ASSERT_TRUE(kindOf(kGoldenTable, 175) == pet::FrameKind::Bad);
  const Poke pokes[] = {
      {4, 3, false},     {16, 0, true},                                                               // type, epoch
      {17, 0x13, false}, {17, 0x17, false}, {17, 0x32, true},  {17, 0x42, false},                     // host, heard
      {18, 1, false},    {18, 0, false},    {18, 3, true},     {18, 5, false},    {18, 255, false},   // seats
      {19, 0, true},     {19, 5, true},     {19, 6, false},    {20, 0xFF, true},  {22, 0, true},      // phase
      {23, 0x17, false}, {23, 0x1F, false}, {23, 0x10, true},  {24, 0, true},                         // game
      {23, 0x36, true},  {23, 0x46, false}, {23, 0xF6, false},                                        // its proposer
      {28, 0, true},     {28, 6, true},     {28, 7, false},    {29, 0, true},                         // course
      {30, 0x0F, true},  {30, 0x10, false}, {30, 0x80, false}, {31, 0xFF, true}};                     // players
  checkPokes(kGoldenTable, pokes);
}

void test_a_table_has_two_to_six_seats() {
  pet::TableFrame t = goldenTable();
  t.seats[0] = t.seats[2];  // the host alone, on the first seat
  t.seats[0].live = {};
  t.hostSeat = t.guestsHeard = t.proposer = 0;
  t.players = 1;
  t.seats[1] = t.seats[2] = {};
  t.seatCount = 2;
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Table);
  t.seatCount = 1;
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Bad);

  uint8_t longFrame[300] = {};  // newer radios can send this much; a seventh seat has no place in TableFrame
  t.seatCount = 6;
  pet::encode(t, longFrame, sizeof(longFrame));
  TEST_ASSERT_TRUE(kindOf(longFrame, sizeof(longFrame)) == pet::FrameKind::Table);
  longFrame[18] = 7;
  TEST_ASSERT_TRUE(kindOf(longFrame, sizeof(longFrame)) == pet::FrameKind::Bad);
}

void test_table_comes_from_the_board_on_the_host_seat() {
  pet::TableFrame t;
  pet::SeatFrame seat;
  TEST_ASSERT_TRUE(pet::decode(kGoldenTable, sizeof(kGoldenTable), kGuestMac, t, seat) == pet::FrameKind::Bad);
  const Poke pokes[] = {{104, 2, false}, {104, 3, false}, {104, 0, false},  // the host is Away, Held, Empty
                        {110, 0x12, false}, {111, 0x05, false}, {12, 0x05, false}};  // its MAC, its nonce, `from`
  checkPokes(kGoldenTable, pokes);
}

// The host's seat number is used as an index into the seats, and up to 15 fits into its four bits.
void test_a_host_seat_behind_the_table_is_not_looked_up() {
  struct {
    pet::TableFrame table;
    pet::SeatRecord behind[10];  // seats 6-15, if somebody looked there: each would pass for the host
  } memory;
  static_assert(offsetof(pet::TableFrame, seats) + sizeof(memory.table.seats) == sizeof(pet::TableFrame) &&
                    sizeof(memory) == sizeof(memory.table) + sizeof(memory.behind),
                "nothing lies between the last seat and `behind`");
  for (pet::SeatRecord& seat : memory.behind) seat = goldenTable().seats[2];
  pet::SeatFrame seat;
  uint8_t frame[sizeof(kGoldenTable)];
  std::memcpy(frame, kGoldenTable, sizeof(frame));
  for (uint8_t host = 4; host <= 15; ++host) {
    frame[17] = uint8_t(0x10 | host);
    TEST_ASSERT_TRUE(pet::decode(frame, sizeof(frame), kHostMac, memory.table, seat) == pet::FrameKind::Bad);
  }
}

void test_seat_records_of_a_table() {
  const Poke pokes[] = {
      {32, 2, true},     {32, 3, true},     {32, 4, false},    {32, 255, false},   // state of seat 0
      {43, '7', false},  {51, 0, false},    {51, 11, true},    {53, 0x60, false},  // its card
      {62, 0x7F, true},  {62, 0x80, false}, {65, 0x06, false}, {67, 8, false},     // its live
      {63, 0x0E, true},  {63, 0x01, false}, {63, 0x10, false},                     // seat 0 served itself, seat 4
      {135, 0x0B, true}, {135, 0x04, false},                                       // the host served itself
      {140, 4, false},   {141, 0xFF, true}, {175, 0xFF, true}};                    // seat 3 is empty: not read
  checkPokes(kGoldenTable, pokes);
  TEST_ASSERT_TRUE(kindWithZeros(kGoldenTable, 39, 4) == pet::FrameKind::Bad);  // Here without a nonce
}

// It may leave its own offer, or be the host and be unplugged mid-game: the others must not lose their table.
void test_a_game_may_outlive_its_proposer() {
  pet::TableFrame t = goldenTable();
  t.proposer = 3;  // the empty seat
  for (uint8_t phase = 0; phase <= uint8_t(pet::PartyPhase::Results); ++phase) {
    t.phase = pet::PartyPhase(phase);
    TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Table);
  }
}

void test_nobody_sits_at_a_table_twice() {
  pet::TableFrame t = goldenTable();
  std::memcpy(t.seats[1].mac, kGuestMac, 6);  // restarted: a new seat, and the old one still held
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Table);
  t.seats[1].state = pet::SeatState::Away;
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Bad);
  t.seats[1].state = pet::SeatState::Here;
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Bad);

  t = goldenTable();
  t.seats[1].nonce = t.seats[0].nonce;  // a nonce is one visit: not even a held seat may share it
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Bad);
  t.seats[1].state = pet::SeatState::Empty;
  t.proposer = 0;
  TEST_ASSERT_TRUE(sentKind(t) == pet::FrameKind::Table);
}

// A guest that comes back may get the seat that it served before: the host must not send that on.
void test_a_live_fits_one_seat_and_not_another() {
  pet::PartyLive live = busyLive();  // has served seats 0 and 1
  TEST_ASSERT_TRUE(pet::liveFits(live, 2, 4));
  TEST_ASSERT_FALSE(pet::liveFits(live, 1, 4));
  TEST_ASSERT_FALSE(pet::liveFits(live, 4, 4));  // no such seat
  TEST_ASSERT_FALSE(pet::liveFits(live, 0xFF, 4));
  live.servedMask = 0x10;  // seat 4 exists at a table of six only
  TEST_ASSERT_FALSE(pet::liveFits(live, 2, 4));
  TEST_ASSERT_TRUE(pet::liveFits(live, 2, 6));
}

void test_seat_frame_length_and_header() {
  TEST_ASSERT_TRUE(kindOf(kGoldenSeat, 48) == pet::FrameKind::Bad);
  TEST_ASSERT_TRUE(kindOf(kGoldenSeat, 15) == pet::FrameKind::Bad);
  TEST_ASSERT_TRUE(kindOf(kGoldenSeat, 0) == pet::FrameKind::Bad);
  TEST_ASSERT_TRUE(kindOf(nullptr, 0) == pet::FrameKind::Bad);
  uint8_t longer[60] = {};  // a later version appended something: the tail is ignored
  std::memcpy(longer, kGoldenSeat, sizeof(kGoldenSeat));
  longer[49] = 0xEE;
  TEST_ASSERT_TRUE(kindOf(longer, sizeof(longer)) == pet::FrameKind::Seat);

  const Poke pokes[] = {{0, 'p', false}, {1, 'B', false}, {2, 'g', false}, {3, 2, false}, {4, 0, false}, {4, 3, false},
                        {5, 0xFF, true}, {6, 0, true}};  // a SEAT has no flags, whatever is sent there
  checkPokes(kGoldenSeat, pokes);
  TEST_ASSERT_TRUE(kindWithZeros(kGoldenSeat, 8, 4) == pet::FrameKind::Bad);   // table
  TEST_ASSERT_TRUE(kindWithZeros(kGoldenSeat, 12, 4) == pet::FrameKind::Bad);  // from
  TEST_ASSERT_TRUE(kindWithZeros(kGoldenSeat, 16, 4) == pet::FrameKind::Bad);  // to
}

void test_seat_frame_card_limits() {
  const Poke pokes[] = {
      {20, 0, false},    {20, 1, true},     {20, 3, true},     {20, 4, false},                         // want
      {32, 0, false},    {32, 1, true},     {32, 10, true},                                            // stage
      {34, 0x20, true},  {34, 0x23, true},  {34, 0x24, false}, {34, 0x10, false}, {34, 0, false},      // motif
      {38, 0x50, true},  {38, 0x53, true},  {38, 0x54, false}, {38, 0x60, false}, {38, 0xFF, false}};  // its last step
  checkPokes(kGoldenSeat, pokes);
}

void test_seat_frame_live_limits() {
  const Poke pokes[] = {
      {40, 0xFF, true}, {41, 0xFF, true},  {42, 0x0F, true},  {45, 0xFF, true}, {47, 0xFF, true},  // free values
      {43, 0xBF, true}, {43, 0xC0, false}, {43, 0xE0, false},  // served last: a frame has seats 0-5
      {44, 0x3F, true}, {44, 0x40, false}, {44, 0x80, false},  // served mask
      {46, 0x75, true}, {46, 0x06, false}, {46, 0x0F, false},  // round state 0-5
      {48, 0, true},    {48, 7, true},     {48, 8, false}};    // proposed game
  checkPokes(kGoldenSeat, pokes);
}

}  // namespace

void run_wire_check_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_table_frame_limits);
  RUN_TEST(test_a_table_has_two_to_six_seats);
  RUN_TEST(test_table_comes_from_the_board_on_the_host_seat);
  RUN_TEST(test_a_host_seat_behind_the_table_is_not_looked_up);
  RUN_TEST(test_seat_records_of_a_table);
  RUN_TEST(test_a_game_may_outlive_its_proposer);
  RUN_TEST(test_nobody_sits_at_a_table_twice);
  RUN_TEST(test_a_live_fits_one_seat_and_not_another);
  RUN_TEST(test_seat_frame_length_and_header);
  RUN_TEST(test_seat_frame_card_limits);
  RUN_TEST(test_seat_frame_live_limits);
}
