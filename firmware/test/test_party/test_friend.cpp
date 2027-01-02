// Feature 7: the friends that come by themselves. A player on board 0 presses only what the test says; up to three
// friends sit on the other boards of the same simulated radio.
#include <unity.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <optional>

#include "party_air.h"
#include "party_bench.h"
#include "party_friend.h"
#include "party_suites.h"

namespace {

using namespace pet;

constexpr uint32_t kTickMs = 20;
AirPacket g_packets[64];  // static: the loop stack of the board is small

class Shore {
 public:
  Shore(uint8_t friends, uint32_t seed, uint8_t lossPercent) : friends_(friends), air(g_packets, 64, seed) {
    air.setQuality({lossPercent, 20, 100, 50});
    for (uint8_t i = 0; i <= friends_; ++i) air.setBoard(i, bench::Mac(uint8_t(i + 1)).bytes);
    player.open(now, identity(0, seed), bench::cardOf(bench::kMe));
    for (uint8_t i = 0; i < friends_; ++i) {
      buddy[i].emplace(air.port(uint8_t(i + 1)));
      buddy[i]->open(now, identity(uint8_t(i + 1), seed), friendCard(i));
    }
    buddy[0]->setsLeaf(true);
  }

  void tick() {
    now += kTickMs;
    air.advance(now);
    AirFrame f = {};
    while (air.receive(0, f)) {
      TableFrame t;
      SeatFrame s;
      if (decode(f.data, f.len, f.mac, t, s) == FrameKind::Seat) heard = s;
      player.onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
    }
    player.step(now);
    supper.step(now);
    settled += supper.takeSettlement();
    for (uint8_t i = 0; i < friends_; ++i) {
      while (air.receive(uint8_t(i + 1), f)) buddy[i]->onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
      buddy[i]->step(now);
    }
  }
  void run(uint32_t ms) {
    for (const uint32_t since = now; now - since < ms;) tick();
  }
  // Milliseconds until `done()`.
  template <class Done>
  uint32_t until(uint32_t limitMs, Done done) {
    const uint32_t since = now;
    while (!done()) {
      TEST_ASSERT_TRUE_MESSAGE(now - since < limitMs, "it never happens");
      tick();
    }
    return now - since;
  }
  void untilHere(uint8_t pets) {
    until(20000, [this, pets] { return player.hereCount() == pets; });
  }
  void untilCourse(Course course) {
    until(70000, [this, course] { return in(course); });
  }
  bool in(Course course) const {
    return player.table().phase == PartyPhase::Supper && player.table().course == course;
  }
  const SeatRecord& seatOf(uint8_t board) const {
    static const SeatRecord nobody;
    for (uint8_t i = 0; i < kPartyMax; ++i) {
      const SeatRecord* seat = player.seat(i);
      if (seat != nullptr && seat->mac[5] == board + 1) return *seat;
    }
    return nobody;
  }
  Leaf leaf() const { return player.leaves().size() > 0 ? *player.leaves().at(0) : Leaf{}; }  // the first I can join
  bool hears(PartyEventKind kind) {
    PartyEvent event = {};
    while (player.pollEvent(event)) {
      if (event.kind == kind) return true;
    }
    return false;
  }

 private:
  static PartyIdentity identity(uint8_t board, uint32_t seed) {
    PartyIdentity id = {};
    std::memcpy(id.mac, bench::Mac(uint8_t(board + 1)).bytes, sizeof(id.mac));
    id.nonce = 1000 * seed + board + 1;
    id.seed = 77 * seed + board;
    return id;
  }
  uint8_t friends_;

 public:
  uint32_t now = 0xFFFFF000u;  // wraps after 4 s
  FakeAir air;
  Party player{air.port(0)};
  Supper supper{player};
  std::optional<PartyFriend> buddy[3];
  uint32_t settled = 0;
  SeatFrame heard;  // the last word of a guest
};

// One at a time and static: the loop stack of the board is small.
Shore& shore(uint8_t friends, uint32_t seed, uint8_t lossPercent = 0) {
  static std::optional<Shore> place;
  place.emplace(friends, seed, lossPercent);
  return *place;
}

// --- how they come

void test_friends_come_to_my_leaf_and_have_supper() {
  for (uint32_t seed = 1; seed <= 6; ++seed) {
    const uint8_t friends = uint8_t(1 + seed % 3);
    Shore& v = shore(friends, seed, seed > 3 ? 30 : 0);
    v.player.setLeaf(v.now);
    v.untilHere(uint8_t(friends + 1));
    v.supper.setFedToday(true);
    TEST_ASSERT_TRUE(v.supper.start(v.now));
    v.untilCourse(Course::Card);
    TEST_ASSERT_EQUAL_UINT32(1, v.settled);
    v.run(8000);
    TEST_ASSERT_TRUE(v.player.table().phase == PartyPhase::Gather);
    for (uint8_t i = 0; i < friends; ++i) TEST_ASSERT_TRUE(v.seatOf(uint8_t(i + 1)).live.fedToday());
    v.run(100000);
    TEST_ASSERT_TRUE(v.player.table().phase == PartyPhase::Gather);  // everybody had one today
  }
}

void test_a_friend_thinks_for_1_to_3_s() {
  uint32_t shortest = 9999, longest = 0;
  for (uint32_t seed = 1; seed <= 8; ++seed) {
    Shore& v = shore(1, seed);
    const auto& live = v.buddy[0]->party();
    v.player.setLeaf(v.now);
    v.untilHere(2);
    v.supper.start(v.now);
    const auto took = [&v, &live](Course course, uint32_t (*done)(const PartyLive&)) {
      v.until(40000, [&] { return live.table().phase == PartyPhase::Supper && live.table().course == course; });
      return v.until(4000, [&] { return done(v.seatOf(1).live) != 0; });
    };
    const uint32_t dish = took(Course::Bring, [](const PartyLive& l) { return uint32_t(l.brought()); });
    const uint32_t serve = took(Course::Serve, [](const PartyLive& l) { return uint32_t(l.servedMask); });
    const uint32_t thanks = took(Course::Thanks, [](const PartyLive& l) { return uint32_t(l.thanks()); });
    for (uint32_t ms : {dish, serve, thanks}) {
      TEST_ASSERT_TRUE(ms >= 1000 && ms <= 3000 + 200);  // it takes a moment until I see it
      shortest = std::min(shortest, ms);
      longest = std::max(longest, ms);
    }
  }
  TEST_ASSERT_TRUE(shortest < 1500 && longest > 2500);
}

void test_the_first_friend_sets_a_leaf_when_there_is_none() {
  Shore& v = shore(3, 5);
  const uint32_t took = v.until(9000, [&v] { return v.player.leaves().size() > 0; });
  TEST_ASSERT_TRUE(took >= 3000);
  v.until(9000, [&v] { return v.leaf().seating.here() == 3; });
  TEST_ASSERT_TRUE(v.buddy[0]->party().hosting());
  TEST_ASSERT_EQUAL_STRING("MOSS", v.leaf().card.name);
  TEST_ASSERT_TRUE(v.player.join(v.now, 0));
  v.untilHere(4);
  const uint32_t waited = v.until(20000, [&v] { return v.player.table().phase == PartyPhase::Supper; });
  TEST_ASSERT_UINT32_WITHIN(2500, 8000 + 1000, waited);  // nobody comes any more: it presses Supper
  TEST_ASSERT_TRUE(v.supper.eating());
  v.supper.setFedToday(true);
  v.untilCourse(Course::Card);
  v.run(100000);
  TEST_ASSERT_EQUAL_UINT8(1, v.player.table().supper);  // one supper a day is enough for it
}

void test_a_friend_that_sets_no_leaf_waits_for_one() {
  Shore& v = shore(1, 5);
  v.buddy[0]->setsLeaf(false);
  v.run(30000);
  TEST_ASSERT_EQUAL_UINT8(0, v.player.leaves().size());
}

void test_a_friend_that_sits_alone_joins_my_leaf() {
  Shore& v = shore(1, 9);
  v.until(9000, [&v] { return v.buddy[0]->party().hosting(); });
  v.player.setLeaf(v.now);
  v.untilHere(2);
  TEST_ASSERT_TRUE(v.player.hosting());
}

// Boards with a friend each, and nobody who plays: every one may set a leaf, and in the end they sit around one.
void test_friends_that_all_set_a_leaf_end_up_at_one() {
  for (uint32_t seed = 1; seed <= 24; ++seed) {
    const uint8_t friends = uint8_t(2 + seed % 2);
    Shore& v = shore(friends, seed, seed > 12 ? 30 : 0);
    v.player.leave(v.now);
    for (uint8_t i = 0; i < friends; ++i) v.buddy[i]->setsLeaf(true);
    const auto together = [&v, friends] {
      for (uint8_t i = 0; i < friends; ++i) {
        if (v.buddy[i]->party().hereCount() != friends) return false;
      }
      return true;
    };
    v.until(20000, together);
    v.until(60000, [&v] { return v.buddy[0]->supper().eating(); });  // and one of them starts the supper
    v.until(90000, [&v] { return v.buddy[0]->supper().cardUp(); });
  }
}

void test_friends_wave_and_glow_around_the_leaf() {
  Shore& v = shore(1, 3);
  v.player.setLeaf(v.now);
  v.untilHere(2);
  const PartyLive before = v.seatOf(1).live;
  v.run(40000);
  TEST_ASSERT_TRUE(v.seatOf(1).live.wave() != before.wave());
  TEST_ASSERT_TRUE(v.seatOf(1).live.glow() != before.glow());
}

// --- what the console can do to them

void test_a_friend_goes_home_and_comes_back() {
  Shore& v = shore(1, 4);
  v.player.setLeaf(v.now);
  v.untilHere(2);
  const uint32_t nonce = v.seatOf(1).nonce;
  v.buddy[0]->leave(v.now);
  v.run(1000);
  TEST_ASSERT_TRUE(v.hears(PartyEventKind::Left));
  v.run(20000);
  TEST_ASSERT_EQUAL_UINT8(1, v.player.hereCount());
  TEST_ASSERT_TRUE(v.buddy[0]->party().state() == PartyState::Off);
  v.buddy[0]->back(v.now);
  // At its first knock: under the old number, which has left for good, it would knock in vain for a while.
  TEST_ASSERT_TRUE(v.until(20000, [&v] { return v.player.hereCount() == 2; }) < 4000);
  TEST_ASSERT_TRUE(v.seatOf(1).nonce != nonce);
  TEST_ASSERT_EQUAL_STRING("MOSS", v.seatOf(1).card.name);
}

// The host remembers who has left, so a number that was used once must never come back.
void test_a_friend_never_comes_back_under_an_old_number() {
  Shore& v = shore(1, 4);
  v.player.setLeaf(v.now);
  uint32_t used[6] = {};
  for (uint32_t& nonce : used) {
    v.untilHere(2);
    nonce = v.seatOf(1).nonce;
    TEST_ASSERT_EQUAL_INT(1, std::count(std::begin(used), std::end(used), nonce));
    v.buddy[0]->mute(v.now, 14000);  // out of range: it is lost and draws a new number by itself
    v.run(12000);
    v.untilHere(2);
    TEST_ASSERT_EQUAL_INT(0, std::count(std::begin(used), std::end(used), v.seatOf(1).nonce));
    nonce = v.seatOf(1).nonce;
    v.buddy[0]->leave(v.now);
    v.run(1000);
    v.buddy[0]->back(v.now);
  }
}

// The same for its tables: a supper that was eaten there would not count again.
void test_a_friend_sets_a_new_table_each_time() {
  Shore& v = shore(1, 4);
  uint32_t last = 0;
  for (int visit = 0; visit < 3; ++visit) {
    v.until(9000, [&v] { return v.buddy[0]->party().hosting(); });
    const uint32_t table = v.buddy[0]->party().table().head.table;
    TEST_ASSERT_TRUE(table != last);
    last = table;
    v.buddy[0]->leave(v.now);
    v.run(1000);
    v.buddy[0]->back(v.now);
  }
}

void test_a_friend_that_has_eaten_remembers_it_at_home() {
  Shore& v = shore(1, 4);
  v.player.setLeaf(v.now);
  v.untilHere(2);
  v.supper.start(v.now);
  v.untilCourse(Course::Card);
  v.buddy[0]->leave(v.now);
  v.buddy[0]->back(v.now);  // at once: it says goodbye first
  v.run(1000);
  v.untilHere(2);
  v.run(1000);
  TEST_ASSERT_TRUE(v.seatOf(1).live.fedToday());
}

void test_a_silent_friend_is_in_the_mist_then_lost_then_back() {
  for (uint8_t host = 0; host < 2; ++host) {
    Shore& v = shore(2, 6);
    if (host == 0) {
      v.player.setLeaf(v.now);
    } else {
      v.until(9000, [&v] { return v.player.leaves().size() > 0; });
      v.player.join(v.now, 0);
    }
    v.untilHere(3);
    v.run(1000);
    v.buddy[0]->mute(v.now, 14000);  // as the host too: that is `party hostgone`
    v.run(3500);
    TEST_ASSERT_TRUE(v.seatOf(1).state == SeatState::Away);
    v.run(9000);
    TEST_ASSERT_TRUE(v.seatOf(1).state == SeatState::Empty);
    TEST_ASSERT_EQUAL_UINT8(1, v.buddy[0]->party().hereCount());  // it does not hear us either
    v.until(40000, [&v] { return v.player.hereCount() == 3; });
  }
}

void test_a_friend_changes_its_card() {
  Shore& v = shore(1, 7);
  v.player.setLeaf(v.now);
  v.untilHere(2);
  v.run(500);
  while (v.hears(PartyEventKind::Joined)) {}
  v.buddy[0]->setStage(Stage::Elder);
  v.buddy[0]->setName("river 9 stone");
  v.buddy[0]->setSick(true);
  v.run(500);
  TEST_ASSERT_TRUE(v.hears(PartyEventKind::Grew));
  const PartyCard& card = v.seatOf(1).card;
  TEST_ASSERT_TRUE(card.stage == Stage::Elder);
  TEST_ASSERT_EQUAL_STRING("river  s", card.name);  // letters and spaces only, and 8 of them
  TEST_ASSERT_TRUE(card.sick);
  v.buddy[0]->setName("");
  v.buddy[0]->setSick(false);
  v.run(500);
  TEST_ASSERT_EQUAL_STRING("", card.name);
  TEST_ASSERT_FALSE(card.sick);
}

void test_a_friend_from_another_time() {
  Shore& v = shore(1, 8);
  v.buddy[0]->setOldVersion(true);
  v.buddy[0]->setsLeaf(false);
  v.player.setLeaf(v.now);  // it does not understand my leaf, and sets one itself
  v.until(9000, [&v] { return v.player.leaves().size() > 0; });
  TEST_ASSERT_TRUE(v.leaf().otherVersion);
  TEST_ASSERT_FALSE(v.player.join(v.now, 0));
  v.run(10000);
  TEST_ASSERT_EQUAL_UINT8(1, v.player.hereCount());
  v.buddy[0]->setOldVersion(false);
  v.untilHere(2);
}

void test_two_friends_from_another_time_understand_each_other() {
  Shore& v = shore(2, 8);
  v.buddy[0]->setOldVersion(true);
  v.buddy[1]->setOldVersion(true);
  v.until(20000, [&v] { return v.buddy[0]->party().hereCount() == 2; });
}

void test_a_friend_with_other_game_rules() {
  Shore& v = shore(2, 8);
  v.player.setLeaf(v.now);
  v.untilHere(3);
  v.run(1000);
  const uint8_t ours = v.heard.gamesRev;
  v.buddy[0]->setOtherRules(true);
  v.buddy[1]->setOtherRules(true);
  v.run(1000);
  TEST_ASSERT_TRUE(v.heard.gamesRev != ours);
  TEST_ASSERT_EQUAL_UINT8(3, v.player.hereCount());  // it still has its supper with us

  v.player.leave(v.now);  // and as the host
  v.run(12000);
  v.player.open(v.now, bench::Bench::identity(0x999), bench::cardOf(bench::kMe));
  v.until(9000, [&v] { return v.player.leaves().size() > 0; });
  TEST_ASSERT_TRUE(v.player.join(v.now, 0));
  v.untilHere(3);
  TEST_ASSERT_TRUE(v.player.table().gamesRev != ours);
}

void test_the_three_friends() {
  for (uint8_t i = 0; i < 3; ++i) {
    const PartyCard card = friendCard(i);
    for (const Pet::MotifStep& step : card.motif) TEST_ASSERT_TRUE(step.colour < 4 && step.len >= 2 && step.len <= 5);
    TEST_ASSERT_EQUAL_HEX8(0x7F, card.games);
  }
  TEST_ASSERT_EQUAL_STRING("MOSS", friendCard(0).name);
  TEST_ASSERT_EQUAL_STRING("FERN", friendCard(1).name);
  TEST_ASSERT_EQUAL_STRING("WWWWWWWW", friendCard(2).name);
  TEST_ASSERT_TRUE(friendCard(0).stage == Stage::Cobble && friendCard(2).stage == Stage::Puddingstone);
  TEST_ASSERT_EQUAL_STRING("Pebblit", stageName(friendCard(1).stage));
}

}  // namespace

void run_friend_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_three_friends);
  RUN_TEST(test_friends_come_to_my_leaf_and_have_supper);
  RUN_TEST(test_a_friend_thinks_for_1_to_3_s);
  RUN_TEST(test_the_first_friend_sets_a_leaf_when_there_is_none);
  RUN_TEST(test_a_friend_that_sets_no_leaf_waits_for_one);
  RUN_TEST(test_a_friend_that_sits_alone_joins_my_leaf);
  RUN_TEST(test_friends_that_all_set_a_leaf_end_up_at_one);
  RUN_TEST(test_friends_wave_and_glow_around_the_leaf);
  RUN_TEST(test_a_friend_goes_home_and_comes_back);
  RUN_TEST(test_a_friend_never_comes_back_under_an_old_number);
  RUN_TEST(test_a_friend_sets_a_new_table_each_time);
  RUN_TEST(test_a_friend_that_has_eaten_remembers_it_at_home);
  RUN_TEST(test_a_silent_friend_is_in_the_mist_then_lost_then_back);
  RUN_TEST(test_a_friend_changes_its_card);
  RUN_TEST(test_a_friend_from_another_time);
  RUN_TEST(test_two_friends_from_another_time_understand_each_other);
  RUN_TEST(test_a_friend_with_other_game_rules);
}
