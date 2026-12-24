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

void test_news_of_my_own_pet_take_their_turn() {
  Reader r;
  r.news.say(T::StayingUp);
  r.step(10);
  r.expectLine("staying up for friends");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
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
  RUN_TEST(test_news_of_my_own_pet_take_their_turn);
  RUN_TEST(test_a_knock_that_came_to_nothing_is_told_in_the_box);
  RUN_TEST(test_the_end_of_a_knock_never_hides_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_is_not_told_over_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_goes_when_a_key_acts);
  RUN_TEST(test_other_news_stay_when_a_key_acts);
  RUN_TEST(test_a_full_leaf_is_not_told_twice);
  RUN_TEST(test_a_friend_without_a_name_is_told_by_its_form);
}
