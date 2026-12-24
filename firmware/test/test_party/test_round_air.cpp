// Feature 7: game rounds of several boards on a bad link. Every case runs without loss and with 30 %.
#include <unity.h>

#include "party_suites.h"
#include "round_world.h"

namespace {

using namespace world;

struct Round4 {
  Round4(uint8_t boards, uint32_t run, uint8_t loss) : w(atTheLeaf(boards, 7000 + run, loss, boards)), r(w) {
    for (const uint32_t end = w.time + 10000; w.time < end && !allReady(boards);) r.tick();
    TEST_ASSERT_TRUE_MESSAGE(allReady(boards), w.label("somebody may not play"));
  }
  // The cards with the games went round.
  bool allReady(uint8_t boards) {
    for (uint8_t i = 0; i < boards; ++i) {
      if (!r.round(i).mayPropose()) return false;
    }
    return true;
  }
  // `asks` proposes; everybody is in the countdown.
  void countdown(uint8_t asks) {
    r.ask(asks, Game::Skip);
    r.until(0, PartyPhase::Countdown, 20000, "no countdown");
    r.party(0).deadline(startsAt);
    startsAt = w.time + (startsAt - w.now(0));
  }
  void until(uint32_t at) {
    if (at > w.time) r.run(at - w.time);
  }
  // The boards of `mask` sit together, nobody plays any more, and they can play the next round.
  void expectNextRound(uint32_t mask, const char* what) {
    until(startsAt + 9000 + 4500 + kLongestGameMs + kResultsMs + 2000);  // a new host, the longest game, its card
    w.expectWhole(mask, 20000, what);
    const uint8_t host = w.hostAmong(mask);
    r.until(host, PartyPhase::Gather, kRoundMs + kResultsMs, what);
    r.run(2000);
    uint32_t before[kAirBoards] = {};
    for (uint8_t i = 0; i < kAirBoards; ++i) before[i] = r.player[i].starts;
    r.ask(host, Game::Lift);
    r.until(host, PartyPhase::Playing, 25000, what);
    r.run(5000);
    for (uint8_t i = 0; i < kAirBoards; ++i) {
      const uint32_t wanted = before[i] + ((mask >> i) & 1u);
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(wanted, r.player[i].starts, w.label(what));
    }
  }

  World& w;
  Rounds r;
  uint32_t startsAt = 0;  // on the clock of the world
};

// --- nothing goes wrong but the link

// Everybody plays, and at the end all see the same.
void test_four_friends_play_round_after_round() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    for (uint8_t n = 0; n < 3; ++n) {
      t.countdown(uint8_t((run + n) % 4));
      t.r.until(0, PartyPhase::Results, kCountdownMs + kLateMs + kLongestGameMs + 5000, "no results");
      uint32_t first = t.r.player[0].startsAt, last = first, sum = 0;
      for (const Rounds::Player& p : t.r.player) {
        if (&p == &t.r.player[4]) break;
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(n + 1, p.starts, t.w.label("somebody did not play"));
        TEST_ASSERT_FALSE_MESSAGE(p.plays, t.w.label("still plays"));
        first = std::min(first, p.startsAt);
        last = std::max(last, p.startsAt);
        sum += std::min(p.score, scoreCap(Game::Skip));
      }
      TEST_ASSERT_TRUE_MESSAGE(last - first <= 500, t.w.label("not at the same time"));
      t.r.run(4000);
      for (uint8_t i = 0; i < 4; ++i) {
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(sum, t.r.round(i).total(), t.w.label("another sum"));
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(t.r.round(0).goal(), t.r.round(i).goal(), t.w.label("another goal"));
        TEST_ASSERT_TRUE_MESSAGE(t.r.player[i].show.cardUp() || t.r.player[i].done <= n, t.w.label("no card"));
      }
      t.r.until(0, PartyPhase::Gather, kResultsMs, "no end");
      t.r.run(500);
    }
  });
}

// One watches and one has walked away. The round is over as soon as the players are done.
void test_who_does_not_play_holds_nobody_up() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    t.r.player[(run + 1) % 4].habit = Habit::Watches;
    t.r.player[(run + 2) % 4].habit = Habit::Silent;
    t.countdown(uint8_t(run % 4));
    uint32_t end = 0;
    t.r.until(0, PartyPhase::Results, kCountdownMs + kLateMs + kLongestGameMs + 2000, "somebody is waited for");
    for (uint8_t i = 0; i < 4; ++i) {
      const uint32_t starts = t.r.player[i].starts;
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(t.r.player[i].habit == Habit::Plays ? 1 : 0, starts, t.w.label("who plays"));
      end = std::max(end, t.r.player[i].endsAt);
      if (starts == 0) TEST_ASSERT_GREATER_THAN_UINT32_MESSAGE(30, t.r.player[i].cards, t.w.label("sees no card"));
    }
    TEST_ASSERT_TRUE_MESSAGE(t.w.time - end < 3000, t.w.label("too long after the last game"));
  });
}

void test_two_ask_at_the_same_time() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    TEST_ASSERT_TRUE(t.r.round(1).propose(t.w.now(1), Game::Lamb));
    TEST_ASSERT_TRUE(t.r.round(2).propose(t.w.now(2), Game::Drip));
    t.countdown(uint8_t(3));
    t.r.until(0, PartyPhase::Results, 30000, "no results");
    t.r.until(0, PartyPhase::Gather, 10000, "no end");
    t.r.run(8000);
    TEST_ASSERT_TRUE_MESSAGE(t.r.party(0).table().phase == PartyPhase::Gather, t.w.label("an old Play!"));
    for (uint8_t i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, t.r.player[i].starts, t.w.label("one round"));
  });
}

// --- the host is lost

constexpr uint32_t kBefore[] = {2900, 1000, 100};

void loseTheHost(bool saysGoodbye, int32_t afterStart) {
  inManyRuns([=](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    t.countdown(uint8_t(run % 4));
    t.until(t.startsAt + uint32_t(afterStart));
    if (saysGoodbye) t.r.party(0).leave(t.w.now(0));
    else t.r.unplug(0);
    if (afterStart > 0) {  // everybody plays, and goes on
      for (uint8_t i = 1; i < 4; ++i) {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, t.r.player[i].starts, t.w.label("did not start"));
      }
    }
    t.until(t.startsAt + 3000);
    if (loss == 0) {  // all or nobody
      for (uint8_t i = 2; i < 4; ++i) {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(t.r.player[1].starts, t.r.player[i].starts, t.w.label("some of them"));
      }
      const uint32_t starts = t.r.player[1].starts;
      if (saysGoodbye && afterStart == -2900) TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, starts, t.w.label("not cancelled"));
      if (!saysGoodbye || afterStart > -1000) TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, starts, t.w.label("cancelled"));
    }
    t.until(t.startsAt + 9000 + 4500 + kLongestGameMs + kResultsMs);
    for (uint8_t i = 1; i < 4 && loss == 0; ++i) {  // see "Host lost" in the spec for what loss can do
      const Rounds::Player& p = t.r.player[i];
      TEST_ASSERT_TRUE_MESSAGE(p.done == 0 || p.cards > 0, t.w.label("played, and saw no card"));
    }
    t.r.player[0].habit = Habit::Silent;
    t.expectNextRound(0x0E, "after a lost host");
  });
}

void test_the_host_goes_home_before_the_start() {
  for (uint32_t before : kBefore) loseTheHost(true, -int32_t(before));
}
void test_the_host_is_unplugged_before_the_start() {
  for (uint32_t before : kBefore) loseTheHost(false, -int32_t(before));
}
void test_the_host_is_lost_in_the_game() {
  loseTheHost(true, 1000);
  loseTheHost(false, 1000);
}

// --- a player is lost

// It comes back in time, and its points and its share count again.
void test_a_player_out_of_range_comes_back() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    t.countdown(0);
    t.until(t.startsAt + 500);
    for (uint8_t i = 0; i < 4; ++i) t.r.player[i].endsAt = t.startsAt + 40000;
    t.w.takeAway(2, true);
    t.r.run(9500);
    const uint8_t seat = t.r.party(1).mySeat();
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(3 * winLine(Game::Skip), t.r.round(0).goal(), t.w.label("its share stays"));
    t.w.takeAway(2, false);
    t.r.run(12000);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(4 * winLine(Game::Skip), t.r.round(0).goal(), t.w.label("its share is gone"));
    TEST_ASSERT_EQUAL_UINT8(seat, t.r.party(1).mySeat());
    t.w.expectWhole(0x0F, 5000, "not back");
    for (uint8_t i = 0; i < 4; ++i) t.r.player[i].endsAt = t.w.time + 100;
    t.r.until(0, PartyPhase::Results, 5000, "no results");
    t.startsAt = t.w.time - 20000;
    t.expectNextRound(0x0F, "after a player came back");
  });
}

// They are together again while somebody still plays. At the end everybody's points are on every card.
void expectAllPoints(Round4& t, uint8_t boards) {
  const uint32_t mask = everybody(boards);
  t.w.expectWhole(mask, 5000, "not back");
  const uint8_t host = t.w.hostAmong(mask);
  TEST_ASSERT_TRUE_MESSAGE(t.r.party(host).table().phase == PartyPhase::Playing, t.w.label("the game is over"));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(mask, t.r.party(host).table().players, t.w.label("no player any more"));
  uint16_t sum = 0;
  for (uint8_t i = 0; i < boards; ++i) t.r.player[i].endsAt = std::min(t.r.player[i].endsAt, t.w.time + 100);
  t.r.until(host, PartyPhase::Results, 5000, "no results");
  for (uint8_t i = 0; i < boards; ++i) sum = uint16_t(sum + std::min(t.r.player[i].score, scoreCap(Game::Skip)));
  t.r.run(3000);
  for (uint8_t i = 0; i < boards; ++i) {
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(sum, t.r.round(i).total(), t.w.label("another sum"));
    TEST_ASSERT_TRUE_MESSAGE(t.r.player[i].show.cardUp() || t.r.player[i].done == 0, t.w.label("no card"));
  }
}

// It finishes alone, and its own copy of the table shows the results, and then none any more.
void test_a_result_from_out_of_range_counts() {
  struct Lost {
    uint8_t boards, who;
  };
  for (const Lost lost : {Lost{4, 2}, Lost{4, 0}, Lost{2, 1}, Lost{2, 0}}) {
    for (uint32_t away : {12000, 28000}) {
      inManyRuns([=](uint8_t loss, uint32_t run) {
        Round4 t(lost.boards, run, loss);
        t.countdown(uint8_t(run % lost.boards));
        t.until(t.startsAt + 500);
        for (Rounds::Player& p : t.r.player) p.endsAt = t.startsAt + 60000;
        t.r.player[lost.who].endsAt = t.startsAt + 5000;
        t.w.takeAway(lost.who, true);
        t.r.run(away);
        t.w.takeAway(lost.who, false);
        t.r.run(12000);
        expectAllPoints(t, lost.boards);
      });
    }
  }
}

// Two and two lose sight of each other, and one of their hosts goes back to the other.
void test_a_split_table_heals_during_the_game() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    t.countdown(uint8_t(run % 4));
    t.until(t.startsAt + 500);
    for (Rounds::Player& p : t.r.player) p.endsAt = t.startsAt + 60000;
    for (const bool apart : {true, false}) {
      for (uint8_t a : {0, 1}) {
        for (uint8_t b : {2, 3}) {
          t.w.air.cut(a, b, apart);
          t.w.air.cut(b, a, apart);
        }
      }
      t.r.run(14000);
    }
    expectAllPoints(t, 4);
  });
}

void test_a_board_restarts_in_the_game() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    Round4 t(4, run, loss);
    t.countdown(0);
    t.until(t.startsAt + 1000);
    for (Rounds::Player& p : t.r.player) p.endsAt = t.startsAt + 25000;
    t.r.unplug(2);
    t.r.run(3000);
    t.r.plugIn(2);
    t.w.wish[2] = 0;
    t.r.player[2].starts = 0;
    t.r.run(12000);  // the table is full, but one of the seats is its own
    const uint8_t seat = t.r.party(2).mySeat();
    TEST_ASSERT_TRUE_MESSAGE(t.r.party(2).state() == PartyState::Seated, t.w.label("no seat"));
    TEST_ASSERT_FALSE_MESSAGE(t.r.round(0).of(seat).plays, t.w.label("still a player"));
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(3 * winLine(Game::Skip), t.r.round(0).goal(), t.w.label("its share"));
    t.r.until(0, PartyPhase::Results, kLongestGameMs + kLostMs, "somebody is waited for");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, t.r.player[2].starts, t.w.label("plays again"));
    t.expectNextRound(0x0F, "after a restart");
  });
}

// --- a loop that stands still at the start

void test_four_seconds_of_deafness_at_the_start() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    for (uint8_t who : {0, 2}) {  // the host, a guest
      Round4 t(4, run, loss);
      t.countdown(1);
      t.until(t.startsAt - 100);
      t.r.stall(who, 4000);
      t.until(t.startsAt + 6000);
      for (uint8_t i = 0; i < 4; ++i) {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, t.r.player[i].starts, t.w.label("did not start"));
      }
      const uint32_t late = t.r.player[who].startsAt - t.startsAt;
      TEST_ASSERT_TRUE_MESSAGE(late >= 3800 && late <= 5000, t.w.label("its own time"));
      t.expectNextRound(0x0F, "after a stall");
    }
  });
}

}  // namespace

void run_round_air_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_four_friends_play_round_after_round);
  RUN_TEST(test_who_does_not_play_holds_nobody_up);
  RUN_TEST(test_two_ask_at_the_same_time);
  RUN_TEST(test_the_host_goes_home_before_the_start);
  RUN_TEST(test_the_host_is_unplugged_before_the_start);
  RUN_TEST(test_the_host_is_lost_in_the_game);
  RUN_TEST(test_a_player_out_of_range_comes_back);
  RUN_TEST(test_a_result_from_out_of_range_counts);
  RUN_TEST(test_a_split_table_heals_during_the_game);
  RUN_TEST(test_a_board_restarts_in_the_game);
  RUN_TEST(test_four_seconds_of_deafness_at_the_start);
}
