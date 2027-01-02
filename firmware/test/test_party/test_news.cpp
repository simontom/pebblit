// Feature 7: what the player is told about the friends at the leaf.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"
#include "party_world.h"

namespace {

using namespace bench;

void test_a_host_hears_who_comes_and_goes() {
  Bench b;
  b.host();
  b.expectNoNews();
  b.guest(kFern, SeatWant::Knock);
  b.run(10);
  b.expect(PartyEventKind::Joined, "FERN");
  SeatFrame s = seatOf(kFern, SeatWant::Sit, kMyNonce, b.party.table().head.table);
  s.card.stage = Stage::Elder;
  b.hear(kFern, s);
  b.run(10);
  b.expect(PartyEventKind::Grew, "FERN");
  b.run(2490);
  b.expect(PartyEventKind::Mist, "FERN");
  b.hear(kFern, s);
  b.run(10);
  b.expect(PartyEventKind::Back, "FERN");
  b.run(7990);
  b.expect(PartyEventKind::Mist, "FERN");
  b.expect(PartyEventKind::Lost, "FERN");
  b.guest(kPip, SeatWant::Knock);
  b.run(10);
  b.expect(PartyEventKind::Joined, "PIP");
  b.guest(kPip, SeatWant::Leave);
  b.run(10);
  b.expect(PartyEventKind::Left, "PIP");
  b.guest(kOlga, SeatWant::Knock);
  b.run(2500);
  b.expect(PartyEventKind::Joined, "OLGA");
  b.expect(PartyEventKind::Mist, "OLGA");
  b.guest(kOlga, SeatWant::Leave);  // out of the mist, but it is a goodbye
  b.run(10);
  b.expect(PartyEventKind::Left, "OLGA");
  b.expectNoNews();
}

void test_a_guest_hears_the_same_from_the_table() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  b.sitWithFern(t);
  b.run(10);
  b.expectNoNews();  // who was there before me is no news, nor am I
  t.seats[2].state = SeatState::Away;
  t.seats[3] = recordOf(kOlga);
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Mist, "PIP");
  b.expect(PartyEventKind::Joined, "OLGA");
  t.seats[2] = {};
  t.seats[3] = {};
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Lost, "PIP");   // he was in the mist
  b.expect(PartyEventKind::Left, "OLGA");  // she was not: her goodbye did not reach me
  b.run(2500);
  b.expect(PartyEventKind::Mist, "FERN");
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Back, "FERN");
  t.seats[2] = recordOf(kPip);
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Joined, "PIP");
  t.seats[2].state = SeatState::Held;  // he left in the middle of a game: only his points are still there
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Left, "PIP");
  b.expectNoNews();
}

// His board restarted, or he has another seat now: he is still the same friend.
void test_a_friend_that_restarts_or_moves_is_no_news() {
  const TableFrame before = tableOf({kFern, kMe, kPip});
  TableFrame restarted = before, moved = before;
  restarted.seats[2].nonce = 0x3FF;
  moved.seats[3] = before.seats[2];
  moved.seats[2] = {};
  for (const TableFrame* after : {&restarted, &moved}) {
    Bench b;
    b.sitWithFern(before);
    b.run(10);
    b.hear(kFern, *after);
    b.run(10);
    b.expectNoNews();
  }
}

void test_who_keeps_the_leaf_now() {
  const TableFrame t = tableOf({kFern, kPip, kMe});
  Bench b;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(10);
  b.expect(PartyEventKind::Left, "FERN");
  b.expectNoNews();
  b.hear(kPip, tableOf({kPip, 9, kMe}, 1, 2));
  b.run(10);
  b.expect(PartyEventKind::Joined);
  b.expect(PartyEventKind::NewHost, "PIP");
  b.expectNoNews();

  Bench c;
  c.sitWithFern(tableOf({kFern, kMe}));
  c.run(8000);
  c.expect(PartyEventKind::Mist, "FERN");
  c.expect(PartyEventKind::Lost, "FERN");
  c.expect(PartyEventKind::YouHost, "MOSS");
  c.expectNoNews();

  Bench d;  // the same, but I had no seat any more
  d.sitWithFern(tableOf({kFern, kMe}));
  d.hear(kFern, tableOf({kFern}));
  d.run(8000);
  d.expect(PartyEventKind::Mist, "FERN");
  d.expect(PartyEventKind::Lost, "FERN");
  d.expect(PartyEventKind::YouHost, "MOSS");
  d.expectNoNews();
}

// My table and hers become one again, and PIP comes along with me: nobody says that he went home.
void test_two_halves_of_a_table_meet() {
  Bench b;
  b.host({kPip});
  b.expect(PartyEventKind::Joined, "PIP");
  TableFrame hers = tableOf({kFern, kOlga});
  hers.head.table = b.party.table().head.table;
  hers.guestsHeard = 2;  // more than mine
  b.hear(kFern, hers);
  b.run(150);
  b.hear(kFern, hers);
  b.run(1000);
  b.expectNoNews();  // I still see PIP and my own table
  hers.seats[2] = recordOf(kPip);
  b.hear(kPip, seatOf(kPip, SeatWant::Knock, nonceOf(kFern), hers.head.table));
  b.hear(kFern, hers);
  b.run(10);
  b.expect(PartyEventKind::Joined, "FERN");
  b.expect(PartyEventKind::Joined, "OLGA");
  b.expect(PartyEventKind::NewHost, "FERN");
  b.run(8000);
  b.expect(PartyEventKind::Mist, "FERN");
  b.expectNoNews();
}

// PIP keeps the other half, and my host FERN goes to him. That needs a goodbye, but she does not go home. When she does
// not arrive there, it was one after all.
void test_a_host_that_goes_to_the_other_half_does_not_wave() {
  for (const bool comes : {true, false}) {
    Bench b;
    const TableFrame hers = tableOf({kFern, kMe});
    TableFrame his = tableOf({kPip, kOlga}, 0, 2);
    b.sitWithFern(hers);
    b.hear(kPip, his);
    b.hear(kFern, goodbye(hers));
    b.run(10);
    b.expectNoNews();
    b.run(100);
    his.seats[2] = recordOf(kMe);
    b.hear(kPip, his);
    b.run(10);
    b.expect(PartyEventKind::Joined, "PIP");
    b.expect(PartyEventKind::Joined, "OLGA");
    b.expect(PartyEventKind::NewHost, "PIP");
    if (comes) his.seats[3] = recordOf(kFern);
    if (comes) his.seats[3].nonce = 0x2FF;  // she has a new one since her goodbye
    for (int i = 0; i < 80; ++i) {
      b.hear(kPip, his);
      b.run(100);
    }
    if (!comes) b.expect(PartyEventKind::Left, "FERN");
    b.expectNoNews();
  }
}

// One seat is enough for FERN, although PIP and I do not fit in with her.
void test_a_host_may_have_gone_to_the_last_seat() {
  for (const bool room : {true, false}) {
    Bench b;
    const TableFrame mine = tableOf({kFern, kMe, kPip}, 0, 5);
    b.sitWithFern(mine);
    b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
    b.hear(kOlga, room ? tableOf({kOlga, 6, 7}, 0, 5) : tableOf({kOlga, 6, 7, 8}, 0, 5));
    b.hear(kFern, goodbye(mine));
    b.run(50);
    if (room) b.expectNoNews();
    else b.expect(PartyEventKind::Left, "FERN");
  }
}

// Only a host goes to another one like that. A guest that leaves has gone home.
void test_a_guest_waves_although_another_host_is_near() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kOlga});
  b.sitWithFern(t);
  b.hear(kPip, tableOf({kPip}, 0, 2));
  b.run(10);
  t.seats[2] = {};
  b.hear(kFern, t);
  b.run(10);
  b.expect(PartyEventKind::Left, "OLGA");
  b.expectNoNews();
}

// OLGA was missing after a change of the host, but she comes with news: she sits in the mist.
void test_a_friend_that_was_missing_can_have_changed() {
  Bench b;
  const TableFrame before = tableOf({kFern, kPip, kMe, kOlga});
  b.sitWithFern(before);
  b.hear(kFern, goodbye(before));
  TableFrame t = tableOf({kPip, 9, kMe}, 1, 2);
  b.hear(kPip, t);
  b.run(10);
  b.expect(PartyEventKind::Left, "FERN");
  b.expect(PartyEventKind::Joined);
  b.expect(PartyEventKind::NewHost, "PIP");
  t.seats[3] = recordOf(kOlga, SeatState::Away);
  b.hear(kPip, t);
  b.run(10);
  b.expect(PartyEventKind::Mist, "OLGA");
  b.expectNoNews();
}

// Who was missing at the last table is nobody's news at the next one.
void test_the_missing_are_forgotten_at_another_table() {
  Bench b;
  const TableFrame before = tableOf({kFern, kPip, kMe, kOlga});
  b.sitWithFern(before);
  b.hear(kFern, goodbye(before));
  b.hear(kPip, tableOf({kPip, kMe}, 1, 2));
  b.run(10);
  b.hear(kPip, tableOf({kPip, 9, 8, 7}, 1, 2));  // full without me
  b.party.setLeaf(b.now);
  b.expect(PartyEventKind::Left, "FERN");
  b.expect(PartyEventKind::NewHost, "PIP");
  b.expect(PartyEventKind::LeafFull, "PIP");
  b.run(9000);
  b.expectNoNews();
}

void expectNobodyWaves(world::World& w, uint8_t boards, uint32_t ms) {
  for (const uint32_t end = w.time + ms; w.time < end;) {
    w.tick();
    PartyEvent event = {};
    for (uint8_t i = 0; i < boards; ++i) {
      while (w.party[i].pollEvent(event)) {
        TEST_ASSERT_TRUE_MESSAGE(event.kind != PartyEventKind::Left, w.label("waved goodbye"));
      }
    }
  }
}

// Two and two are out of sight for a while and keep a table each. Nobody goes home, so nobody waves. No frame comes
// late here: a guest must hear the other table before its host goes there, or it takes that for a real goodbye.
void test_nobody_waves_when_two_halves_meet() {
  for (uint32_t run = 0; run < world::kLongRuns; ++run) {
    world::World& w = world::fresh(4, 300 + run, {0, 20, 0, 0});
    w.gather();
    w.expectWhole(world::everybody(4), 20000, "not seated");
    for (const bool apart : {true, false}) {
      for (uint8_t a : {0, 1}) {
        for (uint8_t b : {2, 3}) {
          w.air.cut(a, b, apart);
          w.air.cut(b, a, apart);
        }
      }
      expectNobodyWaves(w, 4, 20000);
    }
    TEST_ASSERT_TRUE_MESSAGE(w.whole(world::everybody(4)), w.label("still two tables"));
  }
}

// A pet without a name is told by its form.
void test_news_carry_the_form_of_the_pet() {
  Bench b;
  b.host();
  SeatFrame s = seatOf(9, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  s.card.stage = Stage::Elder;
  b.hear(9, s);
  b.run(10);
  PartyEvent event = {};
  TEST_ASSERT_TRUE(b.party.pollEvent(event));
  TEST_ASSERT_EQUAL_STRING("", event.name);
  TEST_ASSERT_TRUE(event.stage == Stage::Elder);
  s.card.stage = Stage::Skimmer;
  b.hear(9, s);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.pollEvent(event));
  TEST_ASSERT_TRUE(event.kind == PartyEventKind::Grew && event.stage == Stage::Skimmer);  // what it is now
}

void test_only_the_newest_eight_wait() {
  Bench b;
  b.host();
  SeatFrame s = seatOf(kFern, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  for (int i = 0; i < 10; ++i) {  // Joined, and nine times Grew
    s.card.stage = i % 2 == 0 ? Stage::Cobble : Stage::Elder;
    b.hear(kFern, s);
    b.run(10);
  }
  for (int i = 0; i < 8; ++i) b.expect(PartyEventKind::Grew, "FERN");
  b.expectNoNews();
}

// PIP keeps the leaf now, but has not heard OLGA yet. She sits down a moment later, so there is nothing to tell. Only
// when she does not come, she is lost: nobody heard a goodbye.
void test_a_new_host_does_not_know_everybody_yet() {
  const TableFrame before = tableOf({kFern, kPip, kMe, kOlga});
  const TableFrame first = tableOf({kPip, 9, kMe}, 1, 2);  // 9 is new
  for (const bool comes : {true, false}) {
    Bench b;
    b.sitWithFern(before);
    b.run(10);
    b.hear(kFern, goodbye(before));
    b.hear(kPip, first);
    b.run(10);
    b.expect(PartyEventKind::Left, "FERN");
    b.expect(PartyEventKind::Joined);
    b.expect(PartyEventKind::NewHost, "PIP");
    b.expectNoNews();
    for (int i = 0; i < 80; ++i) {
      b.run(100);
      if (i < 79) b.expectNoNews();
      TableFrame t = first;
      if (comes) t.seats[3] = recordOf(kOlga);
      b.hear(kPip, t);
    }
    b.run(100);
    if (!comes) b.expect(PartyEventKind::Lost, "OLGA");
    b.expectNoNews();
  }
}

void test_the_next_visit_does_not_begin_with_old_news() {
  Bench b;
  b.host({kFern});
  b.party.leave(b.now);  // "FERN joins the leaf!" was still waiting
  b.expectNoNews();
}

}  // namespace

void run_news_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_host_hears_who_comes_and_goes);
  RUN_TEST(test_a_guest_hears_the_same_from_the_table);
  RUN_TEST(test_a_friend_that_restarts_or_moves_is_no_news);
  RUN_TEST(test_who_keeps_the_leaf_now);
  RUN_TEST(test_two_halves_of_a_table_meet);
  RUN_TEST(test_a_host_that_goes_to_the_other_half_does_not_wave);
  RUN_TEST(test_a_host_may_have_gone_to_the_last_seat);
  RUN_TEST(test_a_guest_waves_although_another_host_is_near);
  RUN_TEST(test_a_friend_that_was_missing_can_have_changed);
  RUN_TEST(test_the_missing_are_forgotten_at_another_table);
  RUN_TEST(test_nobody_waves_when_two_halves_meet);
  RUN_TEST(test_news_carry_the_form_of_the_pet);
  RUN_TEST(test_only_the_newest_eight_wait);
  RUN_TEST(test_a_new_host_does_not_know_everybody_yet);
  RUN_TEST(test_the_next_visit_does_not_begin_with_old_news);
}
