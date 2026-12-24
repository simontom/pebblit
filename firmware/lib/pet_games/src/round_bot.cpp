#include "round_bot.h"

#include "time_math.h"

namespace pet::games {

namespace {

// One lambda per game, for std::visit.
template <class... F>
struct PerGame : F... {
  using F::operator()...;
};
template <class... F>
PerGame(F...) -> PerGame<F...>;

constexpr int32_t kHalfFrameMs = 20;
constexpr uint8_t kDripMiddle = 40;

ContinuousInput walkTo(const DripGame& g, int x) {
  ContinuousInput in;
  in.leftHeld = x < g.playerLogicalX() - 2;
  in.rightHeld = x > g.playerLogicalX() + 2;
  return in;
}

// Where to stand for the good drop that gets past the pet first (below y 38); in the middle while none falls.
uint8_t nextDrop(const DripGame& g) {
  int soonest = 1000;
  uint8_t x = kDripMiddle;
  for (int i = 0; i < DripGame::kMaxDrops; ++i) {
    const DripGame::Drop& d = g.drop(i);
    if (!d.active || d.grit || d.y > 38) continue;
    const int ticks = (38 - d.y) / d.vy;
    if (ticks >= soonest) continue;
    soonest = ticks;
    x = uint8_t(d.x);
  }
  return x;
}

// Up when a hop that starts now lands on it, and for a moment after. (No stone is under for less than that moment.)
bool holds(const LambGame& g, int stone, uint32_t now) {
  const uint32_t lands = now + LambGame::kHopMs;
  return g.stone(stone, lands) != LambGame::Under && g.stone(stone, lands + 300u) != LambGame::Under;
}

}  // namespace

void RoundBot::start(pet::Game game, uint32_t seed, uint32_t now, uint8_t skill, bool slowDance) {
  round_ = roundRng(seed);
  lack_ = uint8_t(skill < 100 ? 100 - skill : 0);
  hands_ = pet::Pcg32(mixSeed(seed, 1000u + lack_));  // seats use the salts up to 255
  goalX_ = kDripMiddle;
  next_ = 0;
  planned_ = false;
  running_ = true;
  switch (game) {
    case pet::Game::Leaves: game_.emplace<LeavesGame>().start(now, round_); break;
    case pet::Game::Echo: game_.emplace<EchoGame>().start(now, round_); break;
    case pet::Game::Lift: game_.emplace<LiftGame>().start(now); break;
    case pet::Game::Dance: game_.emplace<DanceGame>().start(now, slowDance, round_); break;
    case pet::Game::Drip: game_.emplace<DripGame>().start(now); break;
    case pet::Game::Skip: game_.emplace<SkipGame>().start(now, round_); break;
    case pet::Game::Lamb: game_.emplace<LambGame>().start(now, round_); break;
    default: game_.emplace<LeavesGame>(); running_ = false; return;  // a number that is no game
  }
  think(now);  // the first aim counts from here, not from the first frame
}

void RoundBot::think(uint32_t now) {
  std::visit([&](auto& g) { act(g, now); }, game_);
}

bool RoundBot::step(uint32_t now) {
  if (!running_) return false;
  const GameOutcome out = std::visit(PerGame{[&](LeavesGame& g) { return g.step(now, round_); },
                                             [&](EchoGame& g) { return g.step(now); },
                                             [&](LiftGame& g) { return g.step(now); },
                                             [&](DanceGame& g) { return g.step(now); },
                                             [&](DripGame& g) { return g.step(now, walkTo(g, goalX_), round_); },
                                             [&](SkipGame& g) { return g.step(now, round_); },
                                             [&](LambGame& g) { return g.step(now, round_); }},
                                     game_);
  running_ = !out.finished;
  if (running_) think(now);
  return running_;
}

uint8_t RoundBot::score() const {
  return uint8_t(std::visit(PerGame{[](const LeavesGame& g) { return g.wins(); },
                                    [](const EchoGame& g) { return g.best(); },
                                    [](const LiftGame& g) { return g.lifted(); },
                                    [](const DanceGame& g) { return g.hits(); },
                                    [](const DripGame& g) { return g.caught(); },
                                    [](const SkipGame& g) { return g.totalSkips(); },
                                    [](const LambGame& g) { return g.crossings(); }},
                            game_));
}

// --- playing

void RoundBot::plan(uint32_t at) {
  actAt_ = at;
  planned_ = true;
}

bool RoundBot::due(uint32_t now) {
  if (!planned_ || !pet::timeReached(now, actAt_)) return false;
  planned_ = false;
  return true;
}

// The right button, or any of the three after a slip.
pet::Button RoundBot::choose(pet::Button right, uint32_t slipPermille) {
  return hands_.below(1000) < slipPermille ? pet::Button(hands_.below(3)) : right;
}

// Up to 400 ms too early or too late without any skill. A press waits for the next frame, so half a frame comes off.
int32_t RoundBot::timing() {
  const int32_t spread = int32_t(lack_) * 4;
  return int32_t(hands_.below(uint32_t(2 * spread + 1))) - spread - kHalfFrameMs;
}

// When to press for `mark` on a meter that starts at 0 now and swings to 100 and back once per period.
uint32_t RoundBot::aim(uint32_t now, int mark, uint32_t periodMs) {
  const int32_t wait = int32_t(uint32_t(mark) * periodMs / 200u) + timing();
  return now + uint32_t(wait > 0 ? wait : 0);
}

void RoundBot::act(LeavesGame& g, uint32_t now) {
  if (g.phase() != 2) return;
  if (!planned_) plan(now + 600u + hands_.below(800));
  if (due(now)) g.onButton(choose(pet::Button(g.slotOfLeaf(g.hiddenLeaf())), lack_ * 10u), PressKind::Short, now);
}

// One slip ends the round, and there are up to 42 presses: the chance has to fall steeply with the skill.
void RoundBot::act(EchoGame& g, uint32_t now) {
  if (g.phase() != 1) {
    next_ = 0;
    return;
  }
  if (!planned_) plan(now + 350u);
  if (!due(now)) return;
  const uint32_t lack2 = uint32_t(lack_) * lack_;
  g.onButton(choose(pet::Button(g.stoneAt(next_++)), lack2 * lack2 / 100000u), PressKind::Short, now);
}

void RoundBot::act(LiftGame& g, uint32_t now) {
  if (g.phase() != 0) return;
  if (!planned_) plan(aim(now, LiftGame::kZoneCentre, g.periodMs()));
  if (due(now)) g.onButton(pet::Button::Mid, PressKind::Down, now);
}

void RoundBot::act(SkipGame& g, uint32_t now) {
  if (g.phase() != 0) return;
  if (!planned_) plan(aim(now, g.target(), g.periodMs()));
  if (due(now)) g.onButton(pet::Button::Mid, PressKind::Down, now);
}

void RoundBot::act(DanceGame& g, uint32_t now) {
  if (next_ == DanceGame::kNotes) return;
  if (!planned_) plan(g.noteTime(next_) + uint32_t(timing()));
  if (due(now)) g.onButton(choose(pet::Button(g.lane(next_++)), lack_ * 10u), PressKind::Down, now);
}

// The less skill, the longer it takes to look again and the more often it just walks somewhere.
void RoundBot::act(DripGame& g, uint32_t now) {
  if (!planned_) plan(now + lack_ * 10u);
  if (due(now)) goalX_ = hands_.below(100) < lack_ ? uint8_t(12u + hands_.below(57)) : nextDrop(g);
}

// The less skill, the longer it stands about, and it hops without looking (with the square: each splash costs a lot).
void RoundBot::act(LambGame& g, uint32_t now) {
  if (g.hopping(now) || g.splashing(now) || g.cheering(now)) return;
  if (!planned_) plan(now + lack_ * 6u);
  if (!due(now)) return;
  if (hands_.below(10000) < uint32_t(lack_) * lack_ || holds(g, g.pos() + 1, now)) {
    g.onButton(pet::Button::Mid, PressKind::Down, now);
  }
}

}  // namespace pet::games
