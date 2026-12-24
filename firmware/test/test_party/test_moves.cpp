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

void test_the_mist_grows_thicker_until_the_friend_is_let_go() {
  Watcher w;
  w.host({kFern});
  w.guest(kFern, SeatWant::Sit);
  uint8_t last = 0;
  bool seen[4] = {};
  for (int i = 0; i < 90 && w.party.seat(1) != nullptr; ++i) {
    w.step(100);
    const uint8_t mist = w.moves.mist(w.now, 1);
    if (w.party.seat(1) != nullptr) TEST_ASSERT_TRUE_MESSAGE(mist >= last && mist <= 3, "the mist must not clear");
    last = mist;
    seen[mist] = true;
  }
  TEST_ASSERT_TRUE(seen[0] && seen[1] && seen[2] && seen[3]);
  TEST_ASSERT_EQUAL_UINT8(0, w.moves.mist(w.now, 1));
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
  std::strcpy(pet.s.name, "MOSS");
  pet.s.stage = Stage::Cobble;
  pet.s.sick = true;
  const PartyCard card = cardFor(pet, 0x15);
  TEST_ASSERT_EQUAL_STRING("MOSS", card.name);
  TEST_ASSERT_TRUE(card.stage == Stage::Cobble && card.sick && card.games == 0x15);
  TEST_ASSERT_TRUE(card.favourite == pet.favouriteFood());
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
  PartyCard other[6] = {card, card, card, card, card, card};
  std::strcpy(other[0].name, "X");
  other[1].stage = Stage::Cobble;
  other[2].favourite = card.favourite == Food::Cracker ? Food::Raindrop : Food::Cracker;
  other[3].sick = !card.sick;
  other[4].motif[kMotifSteps - 1].len = uint8_t(card.motif[kMotifSteps - 1].len ^ 1);
  other[5].games = 2;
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
  RUN_TEST(test_my_own_wave_shows_at_once);
  RUN_TEST(test_a_new_pet_on_an_old_seat_starts_afresh);
  RUN_TEST(test_the_mist_grows_thicker_until_the_friend_is_let_go);
  RUN_TEST(test_the_mist_clears_when_the_friend_is_back);
  RUN_TEST(test_the_card_shows_my_pet);
  RUN_TEST(test_every_change_makes_another_card);
  RUN_TEST(test_the_radio_is_asked_for_25_seconds);
  RUN_TEST(test_a_radio_that_comes_free_ends_the_asking);
}
