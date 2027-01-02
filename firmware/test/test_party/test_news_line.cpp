// Feature 7: how the player reads the news of the leaf, one at a time.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_life.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;
using T = PartyText;

struct Reader : Bench {
  void step(uint32_t ms) {
    run(ms);
    news.step(now, party, lobby.page(now, RadioState::Ready, party));
  }
  // I knock at the leaf of FERN in vain. She is heard until then, but she never speaks to me.
  void knockInVain() {
    const TableFrame leaf = tableOf({kFern});
    joinFern(leaf);
    while (party.state() == PartyState::Joining) {
      hear(kFern, leaf);
      step(100);
    }
  }
  void expectLine(const char* line) {
    char text[kStripChars + 1] = "";
    TEST_ASSERT_TRUE_MESSAGE(news.showing(), line);
    news.text(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING(line, text);
  }
  NewsLine news;
  PartyLobby lobby{now};
};

void test_news_are_read_one_after_the_other() {
  Reader r;
  r.host({kFern, kPip});
  r.step(10);
  r.expectLine("FERN joins the leaf!");
  r.step(2400);
  r.expectLine("FERN joins the leaf!");
  r.step(110);
  r.expectLine("PIP joins the leaf!");
}

void test_the_news_name_the_friend() {
  Reader r;
  r.host({kFern});
  r.step(10);
  r.step(2590);
  r.expectLine("mist hides FERN");
  SeatFrame s = seatOf(kFern, SeatWant::Sit, kMyNonce, r.party.table().head.table);
  s.card.stage = Stage::Elder;
  r.hear(kFern, s);
  r.step(2510);
  r.expectLine("FERN is back!");
  r.step(2510);
  r.expectLine("FERN grew up!");
  r.run(4000);
  r.step(10);  // in the mist again, and then lost
  r.step(2510);
  r.expectLine("lost sight of FERN");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
}

void test_the_news_name_the_new_host() {
  Reader r;
  const TableFrame before = tableOf({kFern, kPip, kMe});
  r.sitWithFern(before);
  r.hear(kFern, goodbye(before));
  r.hear(kPip, tableOf({kPip, kMe}, 1, 2));
  r.step(10);
  r.expectLine("FERN waves goodbye");
  r.step(2510);
  r.expectLine("PIP keeps the leaf");
}

void test_news_of_my_own_pet_take_their_turn() {
  Reader r;
  r.news.say(T::StayingUp);
  r.step(10);
  r.expectLine("staying up for friends");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
  r.step(2510);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_news_of_a_friend_wait_behind_those_of_my_own_pet() {
  Reader r;
  r.host({kFern});
  r.news.say(T::StayingUp);
  r.step(10);
  r.expectLine("staying up for friends");
  r.step(2510);
  r.expectLine("FERN joins the leaf!");
}

void test_news_of_my_own_pet_wait_until_those_of_a_friend_have_been_read() {
  Reader r;
  r.host({kFern});
  r.step(10);
  r.news.say(T::StayingUp);
  r.step(2490);
  r.expectLine("FERN joins the leaf!");
  r.step(10);
  r.expectLine("staying up for friends");
}

void test_after_the_end_of_a_knock_other_news_are_in_the_strip_again() {
  Reader r;
  r.knockInVain();
  r.news.say(T::StayingUp);
  r.step(2010);
  r.expectLine("staying up for friends");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
}

void test_news_can_name_a_number() {
  Reader r;
  r.news.say(T::SupperJoy, 8);
  r.step(10);
  r.expectLine("+8 joy from the supper");
  r.news.say(T::SupperJoy, 5);  // the next one waits for its turn
  r.step(1000);
  r.expectLine("+8 joy from the supper");
  r.step(1510);
  r.expectLine("+5 joy from the supper");
}

void test_news_of_my_own_pet_can_name_a_friend() {
  Reader r;
  r.host({kFern});
  r.news.say(T::SupperJoy, 8);
  r.news.sayAbout(T::NewFriend, "WWWWWWWW");
  r.step(10);
  r.expectLine("+8 joy from the supper");
  r.step(2510);
  r.expectLine("new friend: WWWWWWWW!");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
  r.step(2510);
  r.expectLine("FERN joins the leaf!");
}

// At bedtime a supper can count in the same loop. The same words wait only once, with the newest number.
void test_news_of_my_own_pet_wait_in_a_row() {
  Reader r;
  r.host({kFern});
  r.news.say(T::SupperJoy, 8);
  r.news.say(T::StayingUp);
  r.news.say(T::SupperJoy, 5);
  for (const char* line : {"+5 joy from the supper", "staying up for friends", "FERN joins the leaf!"}) {
    r.step(10);
    r.expectLine(line);
    r.step(2480);
    r.expectLine(line);
    r.step(10);
  }
}

void test_the_newest_of_too_many_news_is_told() {
  Reader r;
  for (T what : {T::SupperJoy, T::StayingUp, T::Rested, T::KeepsLeaf, T::YouKeepLeaf}) r.news.say(what);
  r.step(10);
  r.step(2510);
  r.expectLine("staying up for friends");
  r.step(2510);
  r.expectLine("rested");
  r.step(2510);
  r.expectLine("you keep the leaf now");
  r.step(2510);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_a_knock_that_came_to_nothing_is_told_in_the_box() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.step(kJoinMs + 100);
  r.expectLine("no answer from FERN");
  TEST_ASSERT_TRUE(r.news.aboutMyKnock());
  r.step(1900);
  TEST_ASSERT_TRUE(r.news.showing());
  r.step(110);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_a_seat_that_was_not_found_again_is_told_in_the_box() {
  Reader r;
  r.sitWithFern(tableOf({kFern, kMe}));
  for (int i = 0; i < 100 && r.party.state() != PartyState::Looking; ++i) {
    r.hear(kFern, tableOf({kFern}));
    r.step(100);
  }
  r.expectLine("lost sight of FERN");
  TEST_ASSERT_TRUE(r.news.aboutMyKnock());
}

void test_the_new_host_reads_so_in_the_strip() {
  Reader r;
  r.sitWithFern(tableOf({kFern, kMe}));
  r.hear(kFern, goodbye(tableOf({kFern, kMe})));
  r.step(200);
  r.expectLine("FERN waves goodbye");
  r.step(2510);
  r.expectLine("you keep the leaf now");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
}

TableFrame leafOfPip() {
  TableFrame t = tableOf({kPip});
  t.head.table = kTable + 1;
  return t;
}

// It would stand over the name of that leaf, and Join means that one.
void test_the_end_of_a_knock_never_hides_another_leaf() {
  Reader r;
  r.knockInVain();
  r.expectLine("no answer from FERN");
  r.hear(kPip, leafOfPip());
  r.step(10);
  r.expectLine("no answer from FERN");  // her leaf is still the one on the page
  r.hear(kFern, goodbye(tableOf({kFern})));
  r.step(10);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_the_end_of_a_knock_is_not_told_over_another_leaf() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.run(kJoinMs - 100);
  r.hear(kPip, leafOfPip());
  r.step(200);
  TEST_ASSERT_TRUE(r.party.state() == PartyState::Looking);
  TEST_ASSERT_FALSE(r.news.showing());
}

// The page says "reaching PIP...", and that is what counts now.
void test_the_end_of_a_knock_is_not_told_during_the_next_one() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.run(kJoinMs);
  r.hear(kPip, leafOfPip());
  TEST_ASSERT_TRUE(r.party.join(r.now, 0));
  r.step(10);
  TEST_ASSERT_TRUE(r.party.state() == PartyState::Joining);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_the_end_of_a_knock_never_hides_a_leaf_from_another_time() {
  Reader r;
  r.knockInVain();
  r.hear(kFern, goodbye(tableOf({kFern})));
  r.hearOtherVersion();
  r.step(10);
  TEST_ASSERT_TRUE(r.lobby.page(r.now, RadioState::Ready, r.party).line1 == T::OtherTime);
  TEST_ASSERT_FALSE(r.news.showing());
}

// I am alone again, and the page offers me the leaf of PIP. That is no reason to forget the goodbye.
void test_other_news_stay_over_another_leaf() {
  Reader r;
  r.host({kFern});
  r.step(10);
  r.guest(kFern, SeatWant::Leave);
  r.run(2500);
  r.hear(kPip, leafOfPip());
  r.step(10);
  TEST_ASSERT_TRUE(r.lobby.page(r.now, RadioState::Ready, r.party).strip == T::OtherLeaf);
  r.expectLine("FERN waves goodbye");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
}

void test_the_end_of_a_knock_goes_when_a_key_acts() {
  Reader r;
  r.knockInVain();
  r.news.keyActs();
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_other_news_stay_when_a_key_acts() {
  Reader r;
  r.host({kFern});
  r.step(10);
  r.news.keyActs();
  r.expectLine("FERN joins the leaf!");
}

void test_a_full_leaf_is_not_told_twice() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.hear(kFern, tableOf({kFern, kPip, kOlga, 5}));
  r.step(10);
  TEST_ASSERT_TRUE(r.party.state() == PartyState::Looking);
  TEST_ASSERT_TRUE(r.lobby.page(r.now, RadioState::Ready, r.party).line2 == T::LeafFull);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_a_friend_without_a_name_is_told_by_its_form() {
  Reader r;
  SeatFrame knock = seatOf(kFern, SeatWant::Knock);
  r.party.setLeaf(r.now);
  r.run(10);
  knock.head.table = r.party.table().head.table;
  knock.card.name[0] = '\0';
  r.hear(kFern, knock);
  r.step(100);
  r.expectLine("Cobble joins the leaf!");
}

}  // namespace

void run_news_line_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_news_are_read_one_after_the_other);
  RUN_TEST(test_the_news_name_the_friend);
  RUN_TEST(test_the_news_name_the_new_host);
  RUN_TEST(test_news_of_my_own_pet_take_their_turn);
  RUN_TEST(test_news_of_a_friend_wait_behind_those_of_my_own_pet);
  RUN_TEST(test_news_of_my_own_pet_wait_until_those_of_a_friend_have_been_read);
  RUN_TEST(test_after_the_end_of_a_knock_other_news_are_in_the_strip_again);
  RUN_TEST(test_news_can_name_a_number);
  RUN_TEST(test_news_of_my_own_pet_can_name_a_friend);
  RUN_TEST(test_news_of_my_own_pet_wait_in_a_row);
  RUN_TEST(test_the_newest_of_too_many_news_is_told);
  RUN_TEST(test_a_knock_that_came_to_nothing_is_told_in_the_box);
  RUN_TEST(test_a_seat_that_was_not_found_again_is_told_in_the_box);
  RUN_TEST(test_the_new_host_reads_so_in_the_strip);
  RUN_TEST(test_the_end_of_a_knock_never_hides_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_is_not_told_over_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_is_not_told_during_the_next_one);
  RUN_TEST(test_the_end_of_a_knock_never_hides_a_leaf_from_another_time);
  RUN_TEST(test_other_news_stay_over_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_goes_when_a_key_acts);
  RUN_TEST(test_other_news_stay_when_a_key_acts);
  RUN_TEST(test_a_full_leaf_is_not_told_twice);
  RUN_TEST(test_a_friend_without_a_name_is_told_by_its_form);
}
