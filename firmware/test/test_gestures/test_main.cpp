// Native tests for the button gesture layer (PLAN.md 3.2, 7.1 "Input"): scripted press patterns.
#include <unity.h>

#include "../test_entry.h"

#include <vector>

#include "gestures.h"
#include "home_keys.h"

using namespace pet;

void setUp() {}
void tearDown() {}

namespace {

struct Ev {
  Button b;
  Press p;
  uint32_t t;
};

// Drives an InputGestures at 5 ms per sample and collects every event.
struct Rig {
  InputGestures g;
  uint32_t t;
  bool l = false, m = false, r = false;
  std::vector<Ev> ev;

  explicit Rig(uint32_t start = 1000, bool l0 = false, bool m0 = false, bool r0 = false) : t(start) {
    l = l0;
    m = m0;
    r = r0;
    g.update(t, l, m, r);  // first sample
    drain();
  }
  void drain() {
    InputEvent e;
    while (g.next(e)) ev.push_back({e.button, e.press, e.atMs});
  }
  void hold(uint32_t ms) {  // keep the current levels for `ms`
    for (uint32_t i = 0; i < ms; i += 5) {
      t += 5;
      g.update(t, l, m, r);
      drain();
    }
  }
  void set(Button b, bool v) {
    if (b == Button::Left) l = v;
    if (b == Button::Mid) m = v;
    if (b == Button::Right) r = v;
  }
  void press(Button b, uint32_t ms) {  // press, hold for ms, release, idle 50 ms
    set(b, true);
    hold(ms);
    set(b, false);
    hold(50);
  }
  int count(Press p, Button b) const {
    int n = 0;
    for (const Ev& e : ev) n += (e.p == p && e.b == b);
    return n;
  }
  const Ev* first(Press p) const {
    for (const Ev& e : ev)
      if (e.p == p) return &e;
    return nullptr;
  }
};

void expectSeq(const Rig& r, std::vector<Press> want, Button b) {
  std::vector<Press> got;
  for (const Ev& e : r.ev)
    if (e.b == b) got.push_back(e.p);
  TEST_ASSERT_EQUAL_UINT32(want.size(), got.size());
  for (size_t i = 0; i < want.size(); ++i) TEST_ASSERT_EQUAL_UINT8(uint8_t(want[i]), uint8_t(got[i]));
}

}  // namespace

static void test_mid_tap_is_short() {
  Rig r;
  r.press(Button::Mid, 100);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Mid);
}

static void test_mid_long_at_600_once_and_no_short() {
  Rig r;
  uint32_t t0 = r.t;
  r.press(Button::Mid, 1500);
  expectSeq(r, {Press::Down, Press::Long, Press::Up}, Button::Mid);
  const Ev* lg = r.first(Press::Long);
  TEST_ASSERT_EQUAL_UINT32(t0 + 5 + 600, lg->t);  // Down sample at t0+5
}

static void test_mid_just_under_600_is_short() {
  Rig r;
  r.press(Button::Mid, 595);  // released at 595 ms held
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Mid);
}

static void test_right_repeat_after_400_at_8hz() {
  Rig r;
  uint32_t down = r.t + 5;
  r.press(Button::Right, 1000);  // held 1000 ms: repeats at 400, 525, 650, 775, 900
  TEST_ASSERT_EQUAL(5, r.count(Press::Repeat, Button::Right));
  TEST_ASSERT_EQUAL(0, r.count(Press::Short, Button::Right));
  TEST_ASSERT_EQUAL(0, r.count(Press::Long, Button::Right));
  std::vector<uint32_t> at;
  for (const Ev& e : r.ev)
    if (e.p == Press::Repeat) at.push_back(e.t - down);
  const uint32_t want[] = {400, 525, 650, 775, 900};
  for (int i = 0; i < 5; ++i) TEST_ASSERT_EQUAL_UINT32(want[i], at[i]);
}

static void test_right_hold_under_400_is_short() {
  Rig r;
  r.press(Button::Right, 395);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Right);
}

static void test_left_tap_no_nuzzle() {
  Rig r;
  r.press(Button::Left, 120);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Left);
}

static void test_left_hold_350_nuzzles_then_short() {
  Rig r;
  r.press(Button::Left, 350);
  expectSeq(r, {Press::Down, Press::NuzzleStart, Press::Up, Press::NuzzleEnd, Press::Short}, Button::Left);
}

static void test_left_long_hold_nuzzles_and_repeats() {
  Rig r;
  uint32_t down = r.t + 5;
  r.press(Button::Left, 1000);
  expectSeq(r,
            {Press::Down, Press::NuzzleStart, Press::Repeat, Press::Repeat, Press::Repeat, Press::Repeat,
             Press::Repeat, Press::Up, Press::NuzzleEnd},
            Button::Left);
  TEST_ASSERT_EQUAL_UINT32(305, r.first(Press::NuzzleStart)->t - down);  // "more than 300 ms"
}

static void test_a_hold_that_was_used_is_no_tap_too() {
  Rig r;
  r.set(Button::Left, true);
  r.hold(350);
  r.g.useHold();  // Home nuzzled the pet
  r.set(Button::Left, false);
  r.hold(50);
  expectSeq(r, {Press::Down, Press::NuzzleStart, Press::Up, Press::NuzzleEnd}, Button::Left);
  r.press(Button::Left, 100);  // the next tap is a tap again
  TEST_ASSERT_EQUAL(1, r.count(Press::Short, Button::Left));
}

static void test_only_a_hold_can_be_used() {
  Rig r;
  r.g.useHold();  // nothing is held
  r.set(Button::Left, true);
  r.hold(100);
  r.g.useHold();  // not a hold yet
  r.set(Button::Left, false);
  r.hold(50);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Left);
}

static void test_mid_never_repeats_or_nuzzles() {
  Rig r;
  r.press(Button::Mid, 2000);
  TEST_ASSERT_EQUAL(0, r.count(Press::Repeat, Button::Mid));
  TEST_ASSERT_EQUAL(0, r.count(Press::NuzzleStart, Button::Mid));
  TEST_ASSERT_EQUAL(1, r.count(Press::Long, Button::Mid));
}

static void test_dev_menu_chord_at_first_sample() {
  Rig r(5000, false, true, true);
  TEST_ASSERT_TRUE(r.g.devMenu());
  TEST_ASSERT_EQUAL(1, r.count(Press::DevMenu, Button::Mid));
  r.hold(1500);  // keep holding both: swallowed
  r.set(Button::Mid, false);
  r.set(Button::Right, false);
  r.hold(50);
  TEST_ASSERT_EQUAL_UINT32(1, r.ev.size());  // only the DevMenu event
  r.press(Button::Mid, 100);                 // later presses behave normally
  TEST_ASSERT_EQUAL(1, r.count(Press::Short, Button::Mid));
}

static void test_mid_right_later_is_not_a_chord() {
  Rig r;
  r.set(Button::Mid, true);
  r.set(Button::Right, true);
  r.hold(100);
  r.set(Button::Mid, false);
  r.set(Button::Right, false);
  r.hold(50);
  TEST_ASSERT_FALSE(r.g.devMenu());
  TEST_ASSERT_EQUAL(0, r.count(Press::DevMenu, Button::Mid));
  TEST_ASSERT_EQUAL(1, r.count(Press::Short, Button::Mid));
  TEST_ASSERT_EQUAL(1, r.count(Press::Short, Button::Right));
}

static void test_single_button_held_at_boot_is_swallowed() {
  Rig r(0, true, false, false);  // LEFT held to wake from deep sleep
  TEST_ASSERT_FALSE(r.g.devMenu());
  r.hold(800);
  r.set(Button::Left, false);
  r.hold(50);
  TEST_ASSERT_EQUAL_UINT32(0, r.ev.size());
  r.press(Button::Left, 100);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Left);
}

static void test_swallow_held_press() {
  Rig r;
  r.set(Button::Mid, true);
  r.hold(5);
  TEST_ASSERT_EQUAL(1, r.count(Press::Down, Button::Mid));
  r.g.swallowHeld();  // that press only woke the screen
  r.hold(1000);
  r.set(Button::Mid, false);
  r.hold(50);
  expectSeq(r, {Press::Down}, Button::Mid);
  TEST_ASSERT_FALSE(r.g.held(Button::Mid));
}

static void test_buttons_are_independent() {
  Rig r;
  r.set(Button::Mid, true);
  r.hold(200);
  r.press(Button::Right, 100);  // tap RIGHT while MIDDLE is held
  r.hold(500);
  r.set(Button::Mid, false);
  r.hold(50);
  expectSeq(r, {Press::Down, Press::Up, Press::Short}, Button::Right);
  expectSeq(r, {Press::Down, Press::Long, Press::Up}, Button::Mid);
}

static void test_queue_holds_8_and_counts_drops() {
  InputGestures g;
  uint32_t t = 0;
  g.update(t, false, false, false);
  for (int i = 0; i < 5; ++i) {  // 5 taps = 15 events, never polled
    g.update(t += 5, false, true, false);
    g.update(t += 5, false, false, false);
  }
  TEST_ASSERT_EQUAL_UINT8(8, g.pending());
  TEST_ASSERT_EQUAL_UINT16(7, g.dropped());
  InputEvent e;
  TEST_ASSERT_TRUE(g.next(e));
  TEST_ASSERT_EQUAL_UINT8(uint8_t(Press::Down), uint8_t(e.press));  // the oldest are kept
  int n = 1;
  while (g.next(e)) ++n;
  TEST_ASSERT_EQUAL(8, n);
  TEST_ASSERT_FALSE(g.next(e));
}

static void test_millis_wraparound() {
  Rig r(0xFFFFFF00u);
  r.press(Button::Mid, 800);  // crosses 2^32 while held
  expectSeq(r, {Press::Down, Press::Long, Press::Up}, Button::Mid);
  Rig q(0xFFFFFE00u);
  q.press(Button::Right, 700);
  TEST_ASSERT_EQUAL(3, q.count(Press::Repeat, Button::Right));  // 400, 525, 650
}

static void test_sparse_samples_do_not_burst_repeats() {
  InputGestures g;
  g.update(0, false, false, false);
  g.update(5, false, false, true);  // Down
  g.update(1000, false, false, true);  // a 995 ms gap (e.g. a slow frame)
  g.update(1005, false, false, true);
  InputEvent e;
  int repeats = 0;
  while (g.next(e)) repeats += e.press == Press::Repeat;
  TEST_ASSERT_EQUAL(1, repeats);  // one, then the 8 Hz cadence restarts from now
  g.update(1130, false, false, true);
  while (g.next(e)) repeats += e.press == Press::Repeat;
  TEST_ASSERT_EQUAL(2, repeats);
}

static void test_reset() {
  Rig r;
  r.set(Button::Mid, true);
  r.hold(100);
  r.g.reset();
  TEST_ASSERT_FALSE(r.g.held(Button::Mid));
  TEST_ASSERT_EQUAL_UINT8(0, r.g.pending());
}

// Every action on Home that one press of this button gives, from the debounced level on.
static std::vector<HomeKey> homeActs(Button b, uint32_t ms, bool dormant) {
  Rig r;
  r.press(b, ms);
  std::vector<HomeKey> acts;
  for (const Ev& e : r.ev) {
    const HomeKey k = homeKey(e.b, e.p, dormant);
    if (k != HomeKey::None) acts.push_back(k);
  }
  return acts;
}

static void expectActs(std::vector<HomeKey> want, const std::vector<HomeKey>& got) {
  TEST_ASSERT_EQUAL_UINT32(want.size(), got.size());
  for (size_t i = 0; i < want.size(); ++i) TEST_ASSERT_EQUAL_UINT8(uint8_t(want[i]), uint8_t(got[i]));
}

static void test_home_right_hold_turns_the_screen_off() {
  expectActs({HomeKey::ScreenOff}, homeActs(Button::Right, 450, false));
}

// It was dropped while the pet was exploring. It must not brush as well.
static void test_home_right_hold_turns_the_screen_off_while_exploring() {
  expectActs({HomeKey::ScreenOff}, homeActs(Button::Right, 450, true));
}

static void test_home_taps() {
  expectActs({HomeKey::Look}, homeActs(Button::Left, 100, false));
  expectActs({HomeKey::Bubble}, homeActs(Button::Mid, 100, false));
  expectActs({HomeKey::Menu}, homeActs(Button::Right, 100, false));
}

static void test_home_taps_while_exploring_are_the_gentle_actions() {
  expectActs({HomeKey::Nuzzle}, homeActs(Button::Left, 100, true));
  expectActs({HomeKey::Tea}, homeActs(Button::Mid, 100, true));
  expectActs({HomeKey::Brush}, homeActs(Button::Right, 100, true));
}

static void test_home_other_holds() {
  expectActs({HomeKey::HoldStart, HomeKey::HoldEnd}, homeActs(Button::Left, 700, false));
  expectActs({}, homeActs(Button::Left, 700, true));
  expectActs({}, homeActs(Button::Mid, 700, false));
  expectActs({}, homeActs(Button::Mid, 700, true));
}

PET_TEST_MAIN {
  UNITY_BEGIN();
  RUN_TEST(test_mid_tap_is_short);
  RUN_TEST(test_mid_long_at_600_once_and_no_short);
  RUN_TEST(test_mid_just_under_600_is_short);
  RUN_TEST(test_right_repeat_after_400_at_8hz);
  RUN_TEST(test_right_hold_under_400_is_short);
  RUN_TEST(test_left_tap_no_nuzzle);
  RUN_TEST(test_left_hold_350_nuzzles_then_short);
  RUN_TEST(test_left_long_hold_nuzzles_and_repeats);
  RUN_TEST(test_mid_never_repeats_or_nuzzles);
  RUN_TEST(test_dev_menu_chord_at_first_sample);
  RUN_TEST(test_mid_right_later_is_not_a_chord);
  RUN_TEST(test_single_button_held_at_boot_is_swallowed);
  RUN_TEST(test_swallow_held_press);
  RUN_TEST(test_a_hold_that_was_used_is_no_tap_too);
  RUN_TEST(test_only_a_hold_can_be_used);
  RUN_TEST(test_buttons_are_independent);
  RUN_TEST(test_queue_holds_8_and_counts_drops);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_sparse_samples_do_not_burst_repeats);
  RUN_TEST(test_reset);
  RUN_TEST(test_home_right_hold_turns_the_screen_off);
  RUN_TEST(test_home_right_hold_turns_the_screen_off_while_exploring);
  RUN_TEST(test_home_taps);
  RUN_TEST(test_home_taps_while_exploring_are_the_gentle_actions);
  RUN_TEST(test_home_other_holds);
  return UNITY_END();
}
