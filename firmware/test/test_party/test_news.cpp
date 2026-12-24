// Feature 7: what the player is told about the friends at the leaf.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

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

// My table and hers become one again. My friends come along: nobody says that they went home.
void test_two_halves_of_a_table_meet() {
  Bench b;
  b.host({kPip});
  b.expect(PartyEventKind::Joined, "PIP");
  TableFrame hers = tableOf({kFern, kOlga, 9});
  hers.head.table = b.party.table().head.table;
  b.hear(kFern, hers);
  b.run(150);
  b.hear(kFern, hers);
  b.run(10);
  b.expect(PartyEventKind::NewHost, "FERN");
  b.expectNoNews();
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

}  // namespace

void run_news_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_host_hears_who_comes_and_goes);
  RUN_TEST(test_a_guest_hears_the_same_from_the_table);
  RUN_TEST(test_who_keeps_the_leaf_now);
  RUN_TEST(test_two_halves_of_a_table_meet);
  RUN_TEST(test_only_the_newest_eight_wait);
}
