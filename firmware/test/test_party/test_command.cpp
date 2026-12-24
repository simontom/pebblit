// Feature 7: the console commands of a party, as the table "Console commands" of the spec lists them.
#include "crowd_board.h"
#include "party_command.h"
#include "party_page.h"
#include "party_suites.h"

namespace {

using namespace pet;
using crowd::Board;
using crowd::fresh;
using V = PartyVerb;

// --- reading

void expectVerb(const char* line, V verb) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(int(verb), int(readPartyCommand(line).verb), line);
}

void test_every_command_of_the_spec_is_known() {
  expectVerb("party", V::Stat);
  expectVerb("party stat", V::Stat);
  expectVerb("party open", V::Open);
  expectVerb("party set", V::SetLeaf);
  expectVerb("party join", V::Join);
  expectVerb("party supper", V::Supper);
  expectVerb("party leave", V::Leave);
  expectVerb("party skip", V::Skip);
  expectVerb("party sim off", V::SimOff);
  expectVerb("party hostgone", V::HostGone);
  expectVerb("party radio busy", V::RadioBusy);
  expectVerb("party radio fail", V::RadioFail);
  expectVerb("party radio ok", V::RadioOk);
  expectVerb("party stamp clear", V::StampClear);
  expectVerb("party pay on", V::PayOn);
  expectVerb("party pay off", V::PayOff);
  expectVerb("party friend 1 back", V::FriendBack);
  expectVerb("party friend 1 leave", V::FriendLeave);
  expectVerb("party friend 1 sick", V::FriendSick);
  expectVerb("party friend 1 grow", V::FriendGrow);
  expectVerb("party friend 1 old", V::FriendOld);
  expectVerb("party friend 1 rules", V::FriendRules);
}

void expectSim(const char* line, uint8_t friends, uint8_t loss, bool air) {
  const PartyCommand c = readPartyCommand(line);
  TEST_ASSERT_EQUAL_INT_MESSAGE(int(V::Sim), int(c.verb), line);
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(friends, c.value, line);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(loss, c.lossPercent, line);
  TEST_ASSERT_TRUE_MESSAGE(air == c.air, line);
}

void test_sim_takes_a_loss_or_the_real_radio() {
  expectSim("party sim 1", 1, 0, false);
  expectSim("party sim 3 30", 3, 30, false);
  expectSim("party sim 2 air", 2, 0, true);
  expectSim("party  sim 2  5 ", 2, 5, false);
}

void test_table_says_how_many_leaves() {
  const PartyCommand full = readPartyCommand("party table full"), two = readPartyCommand("party table two"),
                     four = readPartyCommand("party table four");
  TEST_ASSERT_TRUE(full.verb == V::Table && full.full && full.value == 1);
  TEST_ASSERT_TRUE(two.verb == V::Table && !two.full && two.value == 2);
  TEST_ASSERT_TRUE(four.verb == V::Table && !four.full && four.value == 4);
}

void test_what_a_friend_can_be_told() {
  const PartyCommand mute = readPartyCommand("party friend 2 mute 12");
  TEST_ASSERT_TRUE(mute.verb == V::FriendMute && mute.who == 2 && mute.value == 12);
  const PartyCommand stage = readPartyCommand("party friend 3 stage 10");
  TEST_ASSERT_TRUE(stage.verb == V::FriendStage && stage.who == 3 && stage.value == 10);
  const PartyCommand name = readPartyCommand("party friend 1 name OAK");
  TEST_ASSERT_TRUE(name.verb == V::FriendName && name.who == 1);
  TEST_ASSERT_EQUAL_STRING("OAK", name.name);
  const PartyCommand cut = readPartyCommand("party friend 1 name WWWWWWWWWW");
  TEST_ASSERT_EQUAL_STRING("WWWWWWWW", cut.name);
  const PartyCommand nameless = readPartyCommand("party friend 1 name -");
  TEST_ASSERT_TRUE(nameless.verb == V::FriendName);
  TEST_ASSERT_EQUAL_STRING("", nameless.name);
}

void test_a_slip_is_no_command() {
  for (const char* line :
       {"party opne", "party sim", "party sim 0", "party sim 4", "party sim 2 101", "party sim 2 x", "party sim 2 -5",
        "party sim 1x", "party table", "party table three", "party radio", "party pay", "party stamp", "party friend",
        "party friend 1", "party friend 0 back", "party friend 4 back", "party friend 1 mute", "party friend 1 mute 0",
        "party friend 1 stage 0", "party friend 1 stage 11", "party friend 1 name", "party friend 1 name R2",
        "party friend 1 sick 5", "party friend 1 jump", "party open now", "party friend 1 mute 99999999999"}) {
    expectVerb(line, V::Unknown);
  }
}

// --- doing

struct Console {
  explicit Console(Board& board) : b(&board) {}
  const char* say(const char* line, uint8_t leaf = kNoLeaf) {
    return runPartyCommand(b->now, readPartyCommand(line), {b->player, b->supper, &b->crowd, leaf});
  }
  void ok(const char* line) { TEST_ASSERT_EQUAL_STRING_MESSAGE("ok", say(line), line); }
  // One line, and nothing happens.
  void refused(const char* line) {
    const char* answer = say(line);
    TEST_ASSERT_NOT_NULL_MESSAGE(answer, line);
    TEST_ASSERT_TRUE_MESSAGE(std::strncmp(answer, "party: ", 7) == 0 && !std::strchr(answer, '\n'), line);
  }
  Board* b;
};

void test_set_and_supper_and_skip() {
  Board& b = fresh(1);
  Console c(b);
  c.refused("party supper");
  c.refused("party skip");
  c.ok("party set");
  TEST_ASSERT_TRUE(b.player.hosting());
  c.refused("party set");
  c.refused("party supper");  // nobody to have it with
  c.refused("party skip");
  b.untilHere(2);
  c.ok("party supper");
  TEST_ASSERT_TRUE(b.player.table().phase == PartyPhase::Supper);
  c.refused("party supper");
  for (Course next : {Course::Bring, Course::Look, Course::Serve, Course::Thanks, Course::Finale, Course::Card}) {
    c.ok("party skip");
    TEST_ASSERT_TRUE(b.player.table().course == next);
    b.run(200);
  }
  c.ok("party skip");
  TEST_ASSERT_TRUE(b.player.table().phase == PartyPhase::Gather);
  c.ok("party skip");  // the wait for the next one
  TEST_ASSERT_TRUE(b.player.table().phase == PartyPhase::Supper);
}

void test_join_takes_the_leaf_on_the_screen() {
  Board& b = fresh(1);
  Console c(b);
  c.refused("party join");
  b.crowd.setLeaves(2, false);
  b.run(500);
  TEST_ASSERT_EQUAL_STRING("ok", c.say("party join", 1));
  TEST_ASSERT_EQUAL_STRING(b.leaf(1).card.name, b.player.hostCard().name);
  c.refused("party join");

  Board& other = fresh(1);  // nothing chosen: any leaf with room
  Console d(other);
  other.crowd.setLeaves(1, true);
  other.run(500);
  d.refused("party join");
  other.until(9000, [&other] { return other.player.leaves().size() == 2; });
  d.ok("party join");
  TEST_ASSERT_EQUAL_STRING("MOSS", other.player.hostCard().name);
}

void test_skip_at_the_leaf_of_a_friend() {
  Board& b = fresh(2);
  Console c(b);
  b.sitWithMoss();
  b.run(500);
  c.refused("party supper");  // only the host has that key
  c.ok("party skip");
  b.run(500);
  TEST_ASSERT_TRUE(b.player.table().phase == PartyPhase::Supper);
  c.ok("party skip");
  b.run(500);
  TEST_ASSERT_TRUE(b.player.table().course == Course::Bring);
}

void test_a_friend_goes_and_comes() {
  Board& b = fresh(1);
  Console c(b);
  b.player.setLeaf(b.now);
  b.untilHere(2);
  c.refused("party friend 1 back");  // it is here
  c.ok("party friend 1 leave");
  c.refused("party friend 1 leave");
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT8(1, b.player.hereCount());
  c.refused("party friend 1 leave");
  c.ok("party friend 1 back");
  b.untilHere(2);
  c.ok("party friend 1 mute 4");
  b.run(3500);
  TEST_ASSERT_TRUE(b.player.seat(1)->state == SeatState::Away);
  b.untilHere(2);
  c.refused("party friend 2 leave");  // there is only one
}

void test_a_friend_gets_another_card() {
  Board& b = fresh(1);
  Console c(b);
  c.ok("party friend 1 name OAK");  // also before it comes
  b.player.setLeaf(b.now);
  b.untilHere(2);
  TEST_ASSERT_EQUAL_STRING("OAK", b.nameAt(1));
  c.ok("party friend 1 name -");
  c.ok("party friend 1 stage 7");
  c.ok("party friend 1 sick");
  b.run(500);
  const PartyCard& card = b.player.seat(1)->card;
  TEST_ASSERT_EQUAL_STRING("", card.name);
  TEST_ASSERT_TRUE(card.stage == Stage::Driftle);
  TEST_ASSERT_TRUE(card.sick);
  c.ok("party friend 1 sick");  // and well again
  b.run(500);
  TEST_ASSERT_FALSE(card.sick);
}

void test_a_friend_grows_until_it_is_an_elder() {
  Board& b = fresh(2);
  Console c(b);
  PartyFriend& fern = *b.crowd.who(2);
  c.ok("party friend 2 grow");
  TEST_ASSERT_TRUE(fern.card().stage == Stage::Teen);
  c.ok("party friend 2 grow");
  TEST_ASSERT_TRUE(isAdult(fern.card().stage));
  c.ok("party friend 2 grow");
  TEST_ASSERT_TRUE(fern.card().stage == Stage::Elder);
  c.refused("party friend 2 grow");
  c.ok("party friend 2 stage 1");
  c.ok("party friend 2 grow");
  TEST_ASSERT_TRUE(fern.card().stage == Stage::Child);
}

void test_a_friend_from_another_time_and_back() {
  Board& b = fresh(1);
  Console c(b);
  c.ok("party friend 1 old");
  b.until(9000, [&b] { return b.player.leaves().size() > 0; });
  TEST_ASSERT_TRUE(b.leaf(0).otherVersion);
  c.ok("party friend 1 old");
  b.until(9000, [&b] { return b.player.leaves().size() > 0 && !b.leaf(0).otherVersion; });
}

void test_a_friend_with_other_rules_and_back() {
  Board& b = fresh(1);
  Console c(b);
  b.sitWithMoss();
  const uint8_t ours = b.player.table().gamesRev;
  c.ok("party friend 1 rules");
  b.run(500);
  TEST_ASSERT_TRUE(b.player.table().gamesRev != ours);
  c.ok("party friend 1 rules");
  b.run(500);
  TEST_ASSERT_EQUAL_UINT8(ours, b.player.table().gamesRev);
}

void test_extra_leaves_and_a_host_that_is_gone() {
  Board& b = fresh(1);
  Console c(b);
  c.refused("party hostgone");
  c.ok("party table four");
  b.run(500);
  TEST_ASSERT_EQUAL_UINT8(4, b.player.leaves().size());
  c.refused("party hostgone");  // they are nobody's
  c.ok("party table full");
  b.run(3500);
  b.until(9000, [&b] { return b.crowd.who(1)->party().hosting(); });
  b.run(500);
  c.ok("party hostgone");
}

void test_without_friends_or_a_visit_it_says_so() {
  Board& b = fresh(1);
  b.player.leave(b.now);
  Console c(b);
  TEST_ASSERT_NOT_NULL(std::strstr(c.say("party set"), "not open"));  // also while the goodbye goes out
  b.run(300);
  for (const char* line : {"party set", "party join", "party supper", "party skip", "party table two",
                           "party hostgone", "party friend 1 back", "party friend 1 leave", "party friend 1 mute 5"}) {
    c.refused(line);
  }
  const PartyDesk alone = {b.player, b.supper, nullptr, kNoLeaf};
  for (const char* line : {"party table two", "party hostgone", "party friend 1 back", "party friend 1 sick"}) {
    TEST_ASSERT_NOT_NULL_MESSAGE(std::strstr(runPartyCommand(b.now, readPartyCommand(line), alone), "party sim"), line);
  }
}

void test_the_board_does_the_rest_itself() {
  Board& b = fresh(1);
  Console c(b);
  for (const char* line : {"party", "party open", "party leave", "party sim 2", "party sim off", "party radio busy",
                           "party stamp clear", "party pay off", "party what"}) {
    TEST_ASSERT_NULL_MESSAGE(c.say(line), line);
  }
}

}  // namespace

void run_command_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_command_of_the_spec_is_known);
  RUN_TEST(test_sim_takes_a_loss_or_the_real_radio);
  RUN_TEST(test_table_says_how_many_leaves);
  RUN_TEST(test_what_a_friend_can_be_told);
  RUN_TEST(test_a_slip_is_no_command);
  RUN_TEST(test_set_and_supper_and_skip);
  RUN_TEST(test_join_takes_the_leaf_on_the_screen);
  RUN_TEST(test_skip_at_the_leaf_of_a_friend);
  RUN_TEST(test_a_friend_goes_and_comes);
  RUN_TEST(test_a_friend_gets_another_card);
  RUN_TEST(test_a_friend_grows_until_it_is_an_elder);
  RUN_TEST(test_a_friend_from_another_time_and_back);
  RUN_TEST(test_a_friend_with_other_rules_and_back);
  RUN_TEST(test_extra_leaves_and_a_host_that_is_gone);
  RUN_TEST(test_without_friends_or_a_visit_it_says_so);
  RUN_TEST(test_the_board_does_the_rest_itself);
}
