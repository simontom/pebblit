// Feature 7: how well I hear each pet at the leaf. The console prints it, to be compared with the distance.
#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;

void test_each_guest_has_a_signal_and_a_loss() {
  Bench b;
  b.host({kFern, kPip});  // one frame of each
  b.rssi = -71;
  b.guest(kFern, SeatWant::Sit);
  b.seqOf[kFern] += 2;  // two of its frames never came
  b.guest(kFern, SeatWant::Sit);
  TEST_ASSERT_EQUAL_INT(-71, b.party.reception(1).rssi);
  TEST_ASSERT_EQUAL_UINT8(40, b.party.reception(1).lossPercent);  // 2 of 5
  TEST_ASSERT_EQUAL_INT(-50, b.party.reception(2).rssi);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.reception(2).lossPercent);
}

// A guest hears the other guests too, though it needs only its host.
void test_a_guest_hears_everybody() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe, kPip}));
  TEST_ASSERT_EQUAL_INT(-50, b.party.reception(0).rssi);
  TEST_ASSERT_EQUAL_INT(0, b.party.reception(2).rssi);  // at the leaf, but not a word from it yet
  b.rssi = -88;
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  TEST_ASSERT_EQUAL_INT(-88, b.party.reception(2).rssi);
}

void test_who_is_not_heard_has_no_signal() {
  Bench b;
  b.host({kFern});
  TEST_ASSERT_EQUAL_INT(0, b.party.reception(0).rssi);  // myself
  TEST_ASSERT_EQUAL_INT(0, b.party.reception(2).rssi);  // nobody sits there
  TEST_ASSERT_EQUAL_INT(0, b.party.reception(kNoSeat).rssi);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.reception(kNoSeat).lossPercent);
}

}  // namespace

void run_reception_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_each_guest_has_a_signal_and_a_loss);
  RUN_TEST(test_a_guest_hears_everybody);
  RUN_TEST(test_who_is_not_heard_has_no_signal);
}
