// Feature 7: a game round in the table, and the seats that wait for a player that is gone. The points of a player count
// until the results are over, so its seat is Held until then and no newcomer gets it.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

constexpr uint8_t kAll = 0x0F, kNewcomer = 6;

// A guest of my table is in the round with that many points.
void plays(Bench& b, uint8_t board, uint8_t score) {
  SeatFrame s = seatOf(board, SeatWant::Sit, kMyNonce, b.party.table().head.table);
  s.live.round = b.party.table().round;
  s.live.setRoundState(RoundState::Playing);
  s.live.score = score;
  b.hear(board, s);
}

// I keep a table for `guests`, and the round of `players` runs.
void playWith(Bench& b, std::initializer_list<uint8_t> guests, uint8_t players) {
  b.host(guests);
  TEST_ASSERT_TRUE(b.party.offerRound(b.now, Game::Drip, 1, 15000));
  TEST_ASSERT_TRUE(b.party.startRound(b.now, players, false, 3000));
  uint8_t score = 5;
  for (uint8_t board : guests) plays(b, board, score++);
}

// Everybody but `board` goes on speaking.
void runWithout(Bench& b, uint8_t board, uint32_t ms) {
  for (const uint32_t end = b.now + ms; b.now != end;) {
    b.run(100);
    for (uint8_t other : {kFern, kPip, kOlga}) {
      if (other != board && b.at(uint8_t(other - 1)).nonce == nonceOf(other)) plays(b, other, 7);
    }
  }
}

void expectSeat(const Bench& b, uint8_t index, SeatState state, uint8_t score) {
  TEST_ASSERT_EQUAL_INT(int(state), int(b.at(index).state));
  TEST_ASSERT_EQUAL_UINT8(score, b.at(index).live.score);
}

// --- what the table says about a round

void test_the_table_tells_everybody_about_the_round() {
  Bench b;
  b.party.setGamesRev(7);
  TEST_ASSERT_FALSE(b.party.offerRound(b.now, Game::Drip, 0, 15000));  // I keep no table
  TEST_ASSERT_FALSE(b.party.startRound(b.now, 3, true, 3000));
  b.host({kFern});
  TEST_ASSERT_EQUAL_UINT8(7, b.table.gamesRev);
  TEST_ASSERT_FALSE(b.party.startRound(b.now, 3, true, 3000));  // nothing is offered
  TEST_ASSERT_TRUE(b.party.offerRound(b.now, Game::Drip, 1, 15000));
  b.run(70);
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Offer);
  TEST_ASSERT_TRUE(b.table.game == Game::Drip);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.proposer);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.round);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.players);
  const uint32_t seed = b.table.seed;
  TEST_ASSERT_TRUE(seed != 0);

  TEST_ASSERT_TRUE(b.party.startRound(b.now, 3, true, 3000));
  b.run(70);
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Countdown);
  TEST_ASSERT_EQUAL_UINT8(3, b.table.players);
  TEST_ASSERT_TRUE(b.table.slowDance);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.round);
  TEST_ASSERT_EQUAL_UINT32(seed, b.table.seed);

  TEST_ASSERT_TRUE(b.party.offerRound(b.now, Game::Lamb, 0, 15000));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(2, b.table.round);
  TEST_ASSERT_TRUE(b.table.seed != seed);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.players);
  TEST_ASSERT_FALSE(b.table.slowDance);
}

// One board with other rules in its games, and there is no game that all can play: everybody sees it in its card.
void test_a_friend_with_other_games_can_play_none_of_ours() {
  Bench b;
  b.party.setGamesRev(7);
  b.host();
  SeatFrame s = seatOf(kFern, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  s.card.games = 0x7F;
  s.gamesRev = 7;
  b.hear(kFern, s);
  TEST_ASSERT_EQUAL_UINT8(0x7F, b.at(1).card.games);
  s.gamesRev = 8;
  b.hear(kFern, s);
  TEST_ASSERT_EQUAL_UINT8(0, b.at(1).card.games);

  Bench c;
  c.party.setGamesRev(7);
  c.sitWithFern(tableOf({kFern, kMe}));
  c.run(70);
  TEST_ASSERT_EQUAL_UINT8(7, c.seat.gamesRev);
}

// --- a player that is gone

void test_a_leaver_keeps_its_points_until_the_results_are_over() {
  Bench b;
  playWith(b, {kFern, kPip, kOlga}, kAll);
  b.guest(kFern, SeatWant::Leave);
  b.run(10);
  expectSeat(b, 1, SeatState::Held, 5);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  b.expect(PartyEventKind::Joined, "FERN");
  b.expect(PartyEventKind::Joined, "PIP");
  b.expect(PartyEventKind::Joined, "OLGA");
  b.expect(PartyEventKind::Left, "FERN");

  for (PartyPhase phase : {PartyPhase::Playing, PartyPhase::Results}) {
    TEST_ASSERT_TRUE(b.party.setPhase(b.now, phase, 8000));
    b.guest(kNewcomer, SeatWant::Knock);  // a newcomer finds the table full
    expectSeat(b, 1, SeatState::Held, 5);
  }
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Gather, 0));
  expectSeat(b, 1, SeatState::Empty, 0);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.table().players);
  b.guest(kNewcomer, SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kNewcomer), b.at(1).nonce);
}

// "Again" goes from the results straight to a new offer.
void test_a_new_offer_frees_the_held_seats() {
  Bench b;
  playWith(b, {kFern, kPip}, 7);
  b.guest(kPip, SeatWant::Leave);
  b.run(10);
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Held);
  b.party.setPhase(b.now, PartyPhase::Results, 8000);
  TEST_ASSERT_TRUE(b.party.offerRound(b.now, Game::Drip, 1, 15000));
  expectSeat(b, 2, SeatState::Empty, 0);
}

void test_a_lost_player_is_held_and_gets_its_seat_back() {
  Bench b;
  playWith(b, {kFern, kPip, kOlga}, kAll);
  runWithout(b, kPip, 3000);
  expectSeat(b, 2, SeatState::Away, 6);
  runWithout(b, kPip, 5100);
  expectSeat(b, 2, SeatState::Held, 6);
  TEST_ASSERT_FALSE(b.party.confirmed(2));
  const uint32_t sent = b.sent;
  runWithout(b, kPip, 9000);  // it stays so, however long it takes, and that is no news for the others
  expectSeat(b, 2, SeatState::Held, 6);
  TEST_ASSERT_LESS_THAN_UINT32(9000 / kSendMs + 1, b.sent - sent);
  plays(b, kPip, 9);
  expectSeat(b, 2, SeatState::Here, 9);
  TEST_ASSERT_EQUAL_UINT8(kAll, b.party.table().players);
}

// Whoever only watches has no points, and its seat is free at once.
void test_the_seat_of_a_watcher_is_not_held() {
  Bench b;
  playWith(b, {kFern, kPip}, 3);
  b.guest(kPip, SeatWant::Leave);
  b.run(10);
  expectSeat(b, 2, SeatState::Empty, 0);
}

// --- a board that restarts in the middle of a round

void test_a_restarted_player_takes_a_free_seat_and_its_points_stay() {
  Bench b;
  playWith(b, {kFern, kPip}, 7);
  b.run(3000);
  SeatFrame s = seatOf(kFern, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  s.head.from = 0x999;
  b.hear(kFern, s);
  expectSeat(b, 1, SeatState::Held, 5);
  expectSeat(b, 3, SeatState::Here, 0);
  TEST_ASSERT_EQUAL_UINT32(0x999, b.at(3).nonce);
  TEST_ASSERT_EQUAL_UINT8(7, b.party.table().players);  // it is no player there
}

void test_a_restarted_player_at_a_full_table_gives_its_points_up() {
  Bench b;
  playWith(b, {kFern, kPip, kOlga}, kAll);
  b.run(3000);
  SeatFrame s = seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  s.head.from = 0x999;
  s.live.servedMask = 1u << kPartyMax;  // from a larger table: that does not fit here, but the old points neither
  b.hear(kPip, s);
  expectSeat(b, 2, SeatState::Here, 0);
  TEST_ASSERT_EQUAL_UINT32(0x999, b.at(2).nonce);
  TEST_ASSERT_EQUAL_UINT8(kAll & ~4, b.party.table().players);
}

// Out of sight it kept the other half of the table, and it comes back with a new nonce. Its game never stopped.
void test_a_friend_gets_the_second_seat_of_a_restarted_player() {
  Bench b;
  playWith(b, {kFern, kPip}, 0b0111);
  runWithout(b, kFern, 3000);
  SeatFrame again = seatOf(kFern, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  again.head.from = 0x2FF;  // it restarted
  b.hear(kFern, again);
  TEST_ASSERT_EQUAL_HEX32(0x2FF, b.at(3).nonce);
  expectSeat(b, 1, SeatState::Held, 5);
  const Seating seats(b.party.table());
  TEST_ASSERT_EQUAL_UINT8(1, seats.free());
  TEST_ASSERT_FALSE(seats.fullFor(Mac(kOlga).bytes));  // so OLGA does not turn away
  b.guest(kOlga, SeatWant::Knock);
  TEST_ASSERT_EQUAL_HEX32(nonceOf(kOlga), b.at(1).nonce);
  TEST_ASSERT_EQUAL_UINT8(0b0101, b.party.table().players);  // she does not play for FERN
  b.guest(kNewcomer, SeatWant::Knock);
  TEST_ASSERT_TRUE(Seating(b.party.table()).fullFor(Mac(kNewcomer).bytes));
}

void test_a_player_with_a_new_nonce_that_still_plays_keeps_its_seat() {
  for (RoundState state : {RoundState::Playing, RoundState::Done, RoundState::Left}) {
    for (bool seatFree : {false, true}) {
      Bench b;
      if (seatFree) playWith(b, {kFern, kPip}, 7);
      else playWith(b, {kFern, kPip, kOlga}, kAll);
      b.guest(kPip, SeatWant::Leave);
      b.run(10);
      SeatFrame s = seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table);
      s.head.from = 0x999;
      s.live.round = b.party.table().round;
      s.live.setRoundState(state);
      s.live.score = 9;
      b.hear(kPip, s);
      expectSeat(b, 2, SeatState::Here, 9);
      TEST_ASSERT_EQUAL_UINT32(0x999, b.at(2).nonce);
      TEST_ASSERT_EQUAL_UINT8(seatFree ? 7 : kAll, b.party.table().players);
      TEST_ASSERT_TRUE(b.at(3).state == (seatFree ? SeatState::Empty : SeatState::Here));
      b.run(300);  // every table that I send is checked
    }
  }
}

// Never two present seats with the same board: everybody else would drop such a table. I took the table over and have
// not heard the restarted PIP yet, so I do not know that the old one is gone.
void test_a_held_seat_does_not_come_back_beside_the_restarted_board() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip, kOlga});
  t.phase = PartyPhase::Playing;
  t.left10ms = 5000;
  t.players = 7;
  t.round = 3;
  t.seats[2].state = SeatState::Held;
  t.seats[3] = recordOf(kPip);
  t.seats[3].nonce = 0x999;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.guest(kPip, SeatWant::Sit);  // an old frame, sent again by somebody
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Held);
  TEST_ASSERT_TRUE(b.at(3).state == SeatState::Here);
  b.run(300);  // every table that I send is checked
}

// --- the host itself is a player

void test_the_points_of_a_lost_host_stay() {
  for (bool saidGoodbye : {true, false}) {
    Bench b;
    TableFrame t = tableOf({kFern, kMe, kPip});
    t.phase = PartyPhase::Playing;
    t.left10ms = 8000;
    t.players = 7;
    t.round = 3;
    t.seed = 0x5EED;
    t.game = Game::Skip;
    t.gamesRev = 7;
    t.seats[0].live.score = 11;
    b.party.setGamesRev(7);
    b.sitWithFern(t);
    if (saidGoodbye) b.hear(kFern, goodbye(t));
    if (saidGoodbye) expectSeat(b, 0, SeatState::Held, 11);
    b.run(saidGoodbye ? 100 : 8000);
    TEST_ASSERT_TRUE(b.party.hosting());
    expectSeat(b, 0, SeatState::Held, 11);
    b.run(70);
    TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Playing);
    TEST_ASSERT_TRUE(b.table.game == Game::Skip);
    TEST_ASSERT_EQUAL_UINT32(0x5EED, b.table.seed);
    TEST_ASSERT_EQUAL_UINT8(3, b.table.round);
    TEST_ASSERT_EQUAL_UINT8(7, b.table.players);
    TEST_ASSERT_EQUAL_UINT8(7, b.table.gamesRev);
  }
}

// The number of the round that runs belongs to its seed. I heard of a newer one, and only the next round needs it.
void test_a_new_host_does_not_rename_the_round_that_runs() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Playing;
  t.left10ms = 8000;
  t.players = 7;
  t.round = 3;
  TableFrame before = tableOf({kPip, kMe});  // I come from the half of the table that PIP has kept
  before.round = 5;
  b.hear(kPip, before);
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  b.hear(kPip, before);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.hear(kPip, goodbye(before));
  t.epoch = uint8_t(before.epoch + 1);
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.table().round);
  b.run(1000);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(3, b.party.table().round);
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.offerRound(b.now, Game::Lamb, 1, 15000));
  TEST_ASSERT_EQUAL_UINT8(6, b.party.table().round);
}

// --- seen from the seat that is held: it is mine, so the table is not full

void test_a_lost_player_knocks_at_a_full_table_that_holds_its_seat() {
  Bench b;
  TableFrame t = tableOf({kFern, kPip, kMe, kOlga});
  t.phase = PartyPhase::Playing;
  t.left10ms = 8000;
  t.players = kAll;
  b.sitWithFern(t);
  t.seats[2].state = SeatState::Held;
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(70);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.seat.head.from);
  t.seats[2].state = SeatState::Here;
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.mySeat());
}

// My board restarted, and the table is full because of me: the host clears my old seat when I knock.
void test_a_full_table_with_my_old_seat_has_a_place_for_me() {
  for (SeatState old : {SeatState::Here, SeatState::Away, SeatState::Held}) {
    Bench b;
    TableFrame t = tableOf({kFern, kPip, kMe, kOlga});
    t.phase = PartyPhase::Playing;
    t.left10ms = 8000;
    t.players = kAll;
    t.seats[2].state = old;
    t.seats[2].nonce = 0x900;
    b.hear(kFern, t);
    TEST_ASSERT_FALSE(b.party.leaves().at(0)->full());
    TEST_ASSERT_TRUE(b.party.join(b.now, 0));
    b.run(300);
    b.hear(kFern, t);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
    t.seats[2] = recordOf(kPip);  // somebody else is on it now
    t.seats[2].mac[5] = t.seats[2].card.name[0] = 'X';
    t.seats[2].nonce = 0x901;
    b.hear(kFern, t);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
    TEST_ASSERT_TRUE(b.party.leaves().at(0)->full());
  }
}

}  // namespace

void run_held_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_table_tells_everybody_about_the_round);
  RUN_TEST(test_a_friend_with_other_games_can_play_none_of_ours);
  RUN_TEST(test_a_leaver_keeps_its_points_until_the_results_are_over);
  RUN_TEST(test_a_new_offer_frees_the_held_seats);
  RUN_TEST(test_a_lost_player_is_held_and_gets_its_seat_back);
  RUN_TEST(test_the_seat_of_a_watcher_is_not_held);
  RUN_TEST(test_a_restarted_player_takes_a_free_seat_and_its_points_stay);
  RUN_TEST(test_a_restarted_player_at_a_full_table_gives_its_points_up);
  RUN_TEST(test_a_friend_gets_the_second_seat_of_a_restarted_player);
  RUN_TEST(test_a_player_with_a_new_nonce_that_still_plays_keeps_its_seat);
  RUN_TEST(test_a_held_seat_does_not_come_back_beside_the_restarted_board);
  RUN_TEST(test_the_points_of_a_lost_host_stay);
  RUN_TEST(test_a_new_host_does_not_rename_the_round_that_runs);
  RUN_TEST(test_a_lost_player_knocks_at_a_full_table_that_holds_its_seat);
  RUN_TEST(test_a_full_table_with_my_old_seat_has_a_place_for_me);
}
