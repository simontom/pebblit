#include "gestures.h"

namespace pet {

namespace {
bool reached(uint32_t now, uint32_t at) { return int32_t(now - at) >= 0; }  // wrap-safe now >= at
}  // namespace

void InputGestures::update(uint32_t nowMs, bool left, bool mid, bool right) {
  if (!started_) {
    started_ = true;
    if (mid && right) {
      devMenu_ = true;
      push(Button::Mid, Press::DevMenu, nowMs);
    }
    const bool lv[3] = {left, mid, right};
    for (int i = 0; i < 3; ++i) {
      if (lv[i]) {  // held before we were watching: no Down edge, swallowed until released
        keys_[i] = Key();
        keys_[i].down = true;
        keys_[i].swallowed = true;
        keys_[i].downAt = nowMs;
      }
    }
    return;
  }
  step(Button::Left, left, nowMs);
  step(Button::Mid, mid, nowMs);
  step(Button::Right, right, nowMs);
}

void InputGestures::step(Button b, bool level, uint32_t now) {
  Key& k = keys_[uint8_t(b)];
  if (level && !k.down) {
    k = Key();
    k.down = true;
    k.downAt = now;
    k.nextRepeat = now + kRepeatDelayMs;
    push(b, Press::Down, now);
    return;
  }
  if (!level && k.down) {
    const Key was = k;
    k = Key();
    if (was.swallowed) return;
    push(b, Press::Up, now);
    if (was.nuzzle) push(b, Press::NuzzleEnd, now);
    if (!was.longFired && !was.repeated && !was.used) push(b, Press::Short, now);
    return;
  }
  if (!level || k.swallowed) return;

  const uint32_t heldMs = now - k.downAt;
  if (b == Button::Mid) {
    if (!k.longFired && heldMs >= kLongMs) {
      k.longFired = true;
      push(b, Press::Long, now);
    }
    return;
  }
  if (b == Button::Left && !k.nuzzle && heldMs > kNuzzleMs) {
    k.nuzzle = true;
    push(b, Press::NuzzleStart, now);
  }
  if (reached(now, k.nextRepeat)) {
    k.repeated = true;
    push(b, Press::Repeat, now);
    k.nextRepeat += kRepeatPeriodMs;
    if (reached(now, k.nextRepeat)) k.nextRepeat = now + kRepeatPeriodMs;  // late sample: no burst
  }
}

void InputGestures::push(Button b, Press p, uint32_t t) {
  if (count_ >= kQueueSize) {
    if (dropped_ < 0xFFFF) ++dropped_;
    return;
  }
  queue_[(head_ + count_) % kQueueSize] = InputEvent{b, p, t};
  ++count_;
}

bool InputGestures::next(InputEvent& out) {
  if (!count_) return false;
  out = queue_[head_];
  head_ = uint8_t((head_ + 1) % kQueueSize);
  --count_;
  return true;
}

void InputGestures::swallowHeld() {
  for (Key& k : keys_)
    if (k.down) k.swallowed = true;
}

void InputGestures::useHold() {
  Key& left = keys_[uint8_t(Button::Left)];
  left.used = left.nuzzle;
}

void InputGestures::reset() { *this = InputGestures(); }

}  // namespace pet
