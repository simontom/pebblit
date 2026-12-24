// Feature 7: what the screen remembers about the pets around the leaf, and how it asks for the radio.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_life.h"
#include "party_moves.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;

struct Watcher : Bench {
  void step(uint32_t ms) {
    run(ms);
    moves.step(now, party);
  }
  void says(uint8_t board, uint8_t waves, uint8_t glows) {
    SeatFrame s = seatOf(board, SeatWant::Sit, kMyNonce, party.table().head.table);
    s.live.setWave(waves);
    s.live.setGlow(glows);
    hear(board, s);
  }
  PartyMoves moves;
};

void test_a_wave_begins_when_the_count_goes_up() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 5, 9);  // it has waved before: that is no news
  w.step(10);
  w.says(kFern, 5, 9);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).waveAt);
  w.says(kFern, 6, 9);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).glowAt);
  const uint32_t waved = w.now;
  w.says(kFern, 6, 10);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(waved, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).glowAt);
}

// A new host knows only what it heard last: it says 5 again after 6, until the friend itself has spoken to it.
void test_an_older_count_replays_nothing() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 5, 14);
  w.step(10);
  w.says(kFern, 6, 0);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).glowAt);  // 14, 15, 0: the count wraps
  const uint32_t played = w.now;
  w.says(kFern, 5, 14);
  w.step(10);
  w.step(10);  // and says so in frame after frame
  w.says(kFern, 6, 0);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(played, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(played, w.moves.of(1).glowAt);
  w.says(kFern, 7, 1);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).glowAt);
}

// It waved ten times in the mist. That looks like an older count, but its next wave is one.
void test_a_friend_out_of_the_mist_waves_again() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 5, 0);
  w.step(10);
  w.says(kFern, 15, 0);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).waveAt);
  w.says(kFern, 0, 0);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(1).waveAt);
}

// My host freed my seat because it does not hear me. My pet still does what I press.
void test_my_pet_moves_without_a_seat() {
  Watcher w;
  w.sitWithFern(tableOf({kFern, kMe}));
  w.step(10);
  w.hear(kFern, tableOf({kFern}));
  w.step(10);
  TEST_ASSERT_TRUE(w.party.state() == PartyState::Rejoining && w.party.mySeat() == kNoSeat);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(kNoSeat).waveAt);
  w.party.live().setWave(1);
  w.step(10);
  const uint32_t waved = w.now;
  TEST_ASSERT_EQUAL_UINT32(waved, w.moves.of(kNoSeat).waveAt);
  w.hear(kFern, tableOf({kFern, kMe}));  // seated again: the wave goes on
  w.step(10);
  TEST_ASSERT_NOT_EQUAL(kNoSeat, w.party.mySeat());
  TEST_ASSERT_EQUAL_UINT32(waved, w.moves.of(w.party.mySeat()).waveAt);
}

// The last one of a full table counts like the others.
void test_the_fourth_pet_waves_glows_and_fades() {
  Watcher w;
  TableFrame t = tableOf({kFern, kMe, kPip, kOlga});
  w.sitWithFern(t);
  w.step(10);
  t.seats[3].live.setWave(1);
  t.seats[3].live.setGlow(1);
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(3).waveAt);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(3).glowAt);
  t.seats[3].state = SeatState::Away;
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT8(1, w.moves.mist(w.now, 3));
}

void test_my_own_wave_shows_at_once() {
  Watcher w;
  w.host();
  w.step(10);
  w.party.live().setWave(1);
  w.moves.step(w.now, w.party);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(w.party.mySeat()).waveAt);
}

void test_a_new_pet_on_an_old_seat_starts_afresh() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 1, 0);
  w.step(10);
  w.says(kFern, 2, 0);
  w.step(10);
  TEST_ASSERT_NOT_EQUAL(0, w.moves.of(1).waveAt);
  w.guest(kFern, SeatWant::Leave);
  w.step(10);
  w.guest(kPip, SeatWant::Knock);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).waveAt);
}

// PIP went home and OLGA sat down, and I missed the frames in between.
void test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one() {
  Watcher w;
  TableFrame t = tableOf({kFern, kMe, kPip});
  w.sitWithFern(t);
  w.step(10);
  t.seats[2].live.setWave(1);
  t.seats[2].live.setGlow(1);
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(2).waveAt);
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(2).glowAt);
  t.seats[2] = recordOf(kOlga);
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(2).waveAt);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(2).glowAt);
}

// Her board restarted, and in the very frame that empties her old seat she gets it back.
void test_a_board_that_restarted_does_not_wave_by_itself() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 12, 12);
  w.step(10);
  w.run(kAwayMs);  // so long her old nonce keeps the new one out
  SeatFrame s = seatOf(kFern, SeatWant::Knock, kMyNonce, w.party.table().head.table);
  s.head.from = 0x2FF;
  w.hear(kFern, s);  // she counts from 0 again
  w.step(10);
  TEST_ASSERT_EQUAL_HEX32(0x2FF, w.at(1).nonce);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).waveAt);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(1).glowAt);
}

void test_my_pet_does_not_wave_by_itself_at_the_next_visit() {
  Watcher w;
  w.host();
  for (uint8_t count = 1; count <= 10; ++count) {
    w.party.live().setWave(count);
    w.step(10);
  }
  TEST_ASSERT_EQUAL_UINT32(w.now, w.moves.of(w.party.mySeat()).waveAt);
  w.party.leave(w.now);
  w.run(300);
  w.party.open(w.now, Watcher::identity(0x900), cardOf(kMe));  // it counts from 0 again
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(kNoSeat).waveAt);
  w.party.setLeaf(w.now);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(w.party.mySeat()).waveAt);
}

// It left its own leaf for that of FERN. The counts go on within a visit, but nobody pressed anything.
void test_my_pet_does_not_wave_by_itself_at_the_next_leaf() {
  Watcher w;
  w.host();
  for (uint8_t count = 1; count <= 3; ++count) {
    w.party.live().setWave(count);
    w.party.live().setGlow(count);
    w.step(10);
  }
  w.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_TRUE(w.party.join(w.now, 0));
  w.step(10);
  w.hear(kFern, tableOf({kFern, kMe}));
  w.step(10);
  TEST_ASSERT_TRUE(w.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(w.party.mySeat()).waveAt);
  TEST_ASSERT_EQUAL_UINT32(0, w.moves.of(w.party.mySeat()).glowAt);
}

// A stamp of 0 means "not yet", but the clock comes by there every 49.7 days.
void test_what_begins_at_time_0_is_seen_too() {
  Watcher w;
  w.host({kFern});
  w.says(kFern, 5, 5);
  w.step(10);
  w.says(kFern, 6, 6);
  w.run(10);
  w.moves.step(0, w.party);
  TEST_ASSERT_NOT_EQUAL(0, w.moves.of(1).waveAt);
  TEST_ASSERT_NOT_EQUAL(0, w.moves.of(1).glowAt);
  w.run(kAwayMs);
  TEST_ASSERT_TRUE(w.at(1).state == SeatState::Away);
  w.moves.step(0, w.party);
  TEST_ASSERT_EQUAL_UINT8(1, w.moves.mist(0, 1));
}

void test_the_mist_grows_thicker_until_the_friend_is_let_go() {
  Watcher w;
  w.host({kFern});
  w.guest(kFern, SeatWant::Sit);
  uint8_t last = 0;
  int lasts[4] = {};  // each step of the mist, in tenths of a second
  for (int i = 0; i < 90 && w.party.seat(1) != nullptr; ++i) {
    w.step(100);
    const uint8_t mist = w.moves.mist(w.now, 1);
    if (w.party.seat(1) == nullptr) break;
    TEST_ASSERT_TRUE_MESSAGE(mist >= last && mist <= 3, "the mist must not clear");
    last = mist;
    ++lasts[mist];
  }
  TEST_ASSERT_TRUE(lasts[0] > 0);
  for (int step = 1; step <= 3; ++step) TEST_ASSERT_INT_WITHIN(1, 18, lasts[step]);
  TEST_ASSERT_EQUAL_UINT8(0, w.moves.mist(w.now, 1));
}

// My host does not hear me. My own pet fades like any other.
void test_my_pet_fades_too_while_my_host_does_not_hear_me() {
  Watcher w;
  TableFrame t = tableOf({kFern, kMe});
  w.sitWithFern(t);
  w.step(10);
  t.seats[1].state = SeatState::Away;
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT8(1, w.moves.mist(w.now, w.party.mySeat()));
  for (int i = 0; i < 40; ++i) {
    w.hear(kFern, t);
    w.step(100);
  }
  TEST_ASSERT_EQUAL_UINT8(3, w.moves.mist(w.now, w.party.mySeat()));
}

// PIP is lost and OLGA has his seat. She is in the mist too, but only since now.
void test_the_mist_of_a_new_pet_begins_anew() {
  Watcher w;
  TableFrame t = tableOf({kFern, kMe, kPip});
  w.sitWithFern(t);
  t.seats[2].state = SeatState::Away;
  for (int i = 0; i < 40; ++i) {
    w.hear(kFern, t);
    w.step(100);
  }
  TEST_ASSERT_EQUAL_UINT8(3, w.moves.mist(w.now, 2));
  t.seats[2] = recordOf(kOlga, SeatState::Away);
  w.hear(kFern, t);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT8(1, w.moves.mist(w.now, 2));
}

void test_the_mist_clears_when_the_friend_is_back() {
  Watcher w;
  w.host({kFern});
  w.guest(kFern, SeatWant::Sit);
  for (int i = 0; i < 40; ++i) w.step(100);
  TEST_ASSERT_TRUE(w.moves.mist(w.now, 1) > 0);
  w.guest(kFern, SeatWant::Sit);
  w.step(10);
  TEST_ASSERT_EQUAL_UINT8(0, w.moves.mist(w.now, 1));
}

void test_the_card_shows_my_pet() {
  Pet pet;
  pet.seed(3, 4);
  std::strcpy(pet.s.name, "WWWWWWWW");
  pet.s.stage = Stage::Cobble;
  pet.s.sick = true;
  pet.s.traits[int(Trait::Shy)] = 90;  // it likes a raindrop best
  const PartyCard card = cardFor(pet, 0x15);
  TEST_ASSERT_EQUAL_STRING("WWWWWWWW", card.name);
  TEST_ASSERT_TRUE(card.stage == Stage::Cobble && card.sick && card.games == 0x15);
  TEST_ASSERT_TRUE(card.favourite == Food::Raindrop);
  for (int i = 0; i < kMotifSteps; ++i) {
    TEST_ASSERT_EQUAL_UINT8(pet.motif(i).colour, card.motif[i].colour);
    TEST_ASSERT_EQUAL_UINT8(pet.motif(i).len, card.motif[i].len);
  }
  TEST_ASSERT_TRUE(sameCard(card, cardFor(pet, 0x15)));
}

void test_every_change_makes_another_card() {
  Pet pet;
  pet.seed(3, 4);
  const PartyCard card = cardFor(pet, 1);
  PartyCard other[7] = {card, card, card, card, card, card, card};
  std::strcpy(other[0].name, "X");
  other[1].stage = Stage::Cobble;
  other[2].favourite = card.favourite == Food::Cracker ? Food::Raindrop : Food::Cracker;
  other[3].sick = !card.sick;
  other[4].motif[kMotifSteps - 1].len = uint8_t(card.motif[kMotifSteps - 1].len ^ 1);
  other[5].games = 2;
  other[6].motif[0].colour = uint8_t(card.motif[0].colour ^ 1);
  for (const PartyCard& changed : other) TEST_ASSERT_FALSE(sameCard(card, changed));
}

void test_the_radio_is_asked_for_25_seconds() {
  for (uint32_t start : {1000u, 0xFFFFF000u}) {
    RadioRequest request(start);
    TEST_ASSERT_TRUE(request.state() == RadioState::Starting);  // nobody has said that it is taken
    int asked = 0;
    for (uint32_t t = 0; t < 60000; t += 10) asked += request.ask(start + t);
    TEST_ASSERT_INT_WITHIN(1, 100, asked);
    TEST_ASSERT_TRUE(request.state() == RadioState::StillBusy);
    TEST_ASSERT_FALSE(request.ask(start + 0x80000000u));  // for good
    TEST_ASSERT_TRUE(request.state() == RadioState::StillBusy);
  }
}

void test_a_radio_that_comes_free_ends_the_asking() {
  RadioRequest request(1000);
  TEST_ASSERT_TRUE(request.ask(1000));
  TEST_ASSERT_TRUE(request.state() == RadioState::Busy);
  TEST_ASSERT_FALSE(request.ask(1249));
  TEST_ASSERT_TRUE(request.ask(1250));
  request.got();
  TEST_ASSERT_TRUE(request.state() == RadioState::Starting);
  TEST_ASSERT_FALSE(request.ask(1500));
}

}  // namespace

void run_moves_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_wave_begins_when_the_count_goes_up);
  RUN_TEST(test_an_older_count_replays_nothing);
  RUN_TEST(test_a_friend_out_of_the_mist_waves_again);
  RUN_TEST(test_my_pet_moves_without_a_seat);
  RUN_TEST(test_the_fourth_pet_waves_glows_and_fades);
  RUN_TEST(test_my_own_wave_shows_at_once);
  RUN_TEST(test_a_new_pet_on_an_old_seat_starts_afresh);
  RUN_TEST(test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one);
  RUN_TEST(test_a_board_that_restarted_does_not_wave_by_itself);
  RUN_TEST(test_my_pet_does_not_wave_by_itself_at_the_next_visit);
  RUN_TEST(test_my_pet_does_not_wave_by_itself_at_the_next_leaf);
  RUN_TEST(test_what_begins_at_time_0_is_seen_too);
  RUN_TEST(test_the_mist_grows_thicker_until_the_friend_is_let_go);
  RUN_TEST(test_my_pet_fades_too_while_my_host_does_not_hear_me);
  RUN_TEST(test_the_mist_of_a_new_pet_begins_anew);
  RUN_TEST(test_the_mist_clears_when_the_friend_is_back);
  RUN_TEST(test_the_card_shows_my_pet);
  RUN_TEST(test_every_change_makes_another_card);
  RUN_TEST(test_the_radio_is_asked_for_25_seconds);
  RUN_TEST(test_a_radio_that_comes_free_ends_the_asking);
}
