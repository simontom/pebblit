// Feature 7: random and damaged frames. Whatever decode() accepts is used as an index, an enum or text without
// another look, so every field of every accepted frame is checked here. Ranges are written out from the spec.
#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "party_suites.h"
#include "party_wire.h"
#include "pcg32.h"

namespace {

#ifdef PET_NATIVE
constexpr uint32_t kFrames = 1000000;
#else
constexpr uint32_t kFrames = 20000;  // on the board
#endif

// --- good frames to damage

pet::PartyCard randomCard(pet::Pcg32& rng) {
  pet::PartyCard card;
  const uint32_t letters = rng.below(9);
  for (uint32_t i = 0; i < letters; ++i) card.name[i] = char('A' + rng.below(26));
  card.stage = pet::Stage(1 + rng.below(10));
  card.favourite = pet::Food(rng.below(2));
  card.sick = rng.below(2) != 0;
  for (pet::Pet::MotifStep& step : card.motif) step = {uint8_t(rng.below(4)), uint8_t(2 + rng.below(4))};
  card.games = uint8_t(rng.below(128));
  return card;
}

// `self` is the seat of the player, who cannot serve itself.
pet::PartyLive randomLive(pet::Pcg32& rng, uint8_t self, uint8_t seats) {
  pet::PartyLive live;
  live.gestures = uint8_t(rng.next());
  live.supper = uint8_t(rng.next());
  live.acts = uint8_t(rng.below(16));
  live.setServes(uint8_t(rng.next()));
  live.setServedSeat(uint8_t(rng.below(seats)));
  live.servedMask = uint8_t(rng.below(1u << seats) & ~(1u << self));
  live.round = uint8_t(rng.next());
  live.setRoundState(pet::RoundState(rng.below(6)));
  live.setBest(rng.below(2) != 0);
  live.setChoosing(rng.below(2) != 0);
  live.setFedToday(rng.below(2) != 0);
  live.score = uint8_t(rng.next());
  live.proposal = uint8_t(rng.below(8));
  return live;
}

pet::TableFrame randomTable(pet::Pcg32& rng) {
  pet::TableFrame t;
  t.head = {uint16_t(rng.next()), rng.next() | 1u, 0};
  t.goodbye = rng.below(2) != 0;
  t.slowDance = rng.below(2) != 0;
  t.epoch = uint8_t(rng.next());
  t.seatCount = uint8_t(2 + rng.below(5));
  t.hostSeat = uint8_t(rng.below(t.seatCount));
  t.guestsHeard = uint8_t(rng.below(t.seatCount));
  t.phase = pet::PartyPhase(rng.below(6));
  t.left10ms = uint16_t(rng.next());
  t.round = uint8_t(rng.next());
  t.game = pet::Game(rng.below(7));
  t.proposer = uint8_t(rng.below(t.seatCount));
  t.seed = rng.next();
  t.course = pet::Course(rng.below(7));
  t.supper = uint8_t(rng.next());
  t.players = uint8_t(rng.below(1u << t.seatCount));
  t.gamesRev = uint8_t(rng.next());
  for (uint8_t i = 0; i < t.seatCount; ++i) {
    pet::SeatRecord& seat = t.seats[i];
    seat.state = i == t.hostSeat ? pet::SeatState::Here : pet::SeatState(rng.below(4));
    seat.mac[5] = i;
    seat.nonce = (rng.next() & ~7u) + i + 1;
    seat.card = randomCard(rng);
    seat.live = randomLive(rng, i, t.seatCount);
  }
  t.head.from = t.seats[t.hostSeat].nonce;
  return t;
}

pet::SeatFrame randomSeat(pet::Pcg32& rng) {
  pet::SeatFrame f;
  f.head = {uint16_t(rng.next()), rng.next() | 1u, rng.next() | 1u};
  f.to = rng.next() | 1u;
  f.want = pet::SeatWant(1 + rng.below(3));
  f.epoch = uint8_t(rng.next());
  f.newestRound = uint8_t(rng.next());
  f.gamesRev = uint8_t(rng.next());
  f.card = randomCard(rng);
  f.live = randomLive(rng, uint8_t(rng.below(6)), 6);
  return f;
}

// --- the ranges of an accepted frame: each function names the first field that is out of range, or nullptr

const char* badName(const char (&name)[9]) {
  size_t n = 0;
  while (n < 9 && name[n] != '\0') ++n;
  if (n > 8) return "name without an end";
  for (size_t i = 0; i < n; ++i) {
    const char ch = name[i];
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ')) return "name letter";
  }
  for (size_t i = n; i < 9; ++i) {
    if (name[i] != '\0') return "name padding";
  }
  return n > 0 && (name[0] == ' ' || name[n - 1] == ' ') ? "name not trimmed" : nullptr;
}

const char* badCard(const pet::PartyCard& card) {
  if (const char* what = badName(card.name)) return what;
  if (int(card.stage) < 1 || int(card.stage) > 10) return "stage";
  if (int(card.favourite) > 1) return "favourite";
  for (const pet::Pet::MotifStep& step : card.motif) {
    if (step.colour > 3) return "motif colour";
    if (step.len < 2 || step.len > 5) return "motif length";
  }
  return card.games > 0x7F ? "games" : nullptr;
}

const char* badLive(const pet::PartyLive& live, uint8_t seats) {
  if (live.wave() > 15 || live.glow() > 15 || live.serves() > 31) return "counter";
  if (live.acts > 0x0F || int(live.brought()) > 3 || int(live.thanks()) > 3) return "brought, thanks";
  if (live.servedSeat() >= seats) return "served seat";
  if (live.servedMask >= (1u << seats)) return "served mask";
  if (int(live.roundState()) > 5 || live.playing > 0x7F) return "round state";
  return live.proposal > 7 ? "proposal" : nullptr;
}

const char* badSeats(const pet::TableFrame& t) {
  for (uint8_t i = 0; i < t.seatCount; ++i) {
    const pet::SeatRecord& a = t.seats[i];
    if (int(a.state) > 3) return "seat state";
    if (a.state == pet::SeatState::Empty) continue;
    if (a.nonce == 0) return "seat nonce";
    if (const char* what = badCard(a.card)) return what;
    if (const char* what = badLive(a.live, t.seatCount)) return what;
    if ((a.live.servedMask >> i) & 1u) return "served itself";
    for (uint8_t k = 0; k < i; ++k) {
      const pet::SeatRecord& b = t.seats[k];
      if (b.state == pet::SeatState::Empty) continue;
      if (a.nonce == b.nonce) return "nonce twice";
      const bool held = a.state == pet::SeatState::Held || b.state == pet::SeatState::Held;
      if (!held && std::memcmp(a.mac, b.mac, 6) == 0) return "MAC twice";
    }
  }
  return nullptr;
}

const char* badTable(const pet::TableFrame& t, size_t len, const uint8_t mac[6]) {
  if (t.head.table == 0 || t.head.from == 0) return "header";
  if (t.seatCount < 2 || t.seatCount > 6) return "seats";
  if (len < 32u + 36u * t.seatCount) return "table too short";
  if (t.hostSeat >= t.seatCount) return "host seat";
  const pet::SeatRecord& host = t.seats[t.hostSeat];
  if (host.state != pet::SeatState::Here || host.nonce != t.head.from) return "host";
  if (std::memcmp(host.mac, mac, 6) != 0) return "host MAC";
  if (t.guestsHeard > t.seatCount - 1) return "guests heard";
  if (int(t.phase) > 5) return "phase";
  if (int(t.game) > 6) return "game";
  if (int(t.course) > 6) return "course";
  if (t.players >= (1u << t.seatCount)) return "players";
  if (t.proposer >= t.seatCount) return "proposer";
  return badSeats(t);
}

const char* badSeatFrame(const pet::SeatFrame& f, size_t len) {
  if (len < 49) return "seat frame too short";
  if (f.head.table == 0 || f.head.from == 0 || f.to == 0) return "header";
  if (int(f.want) < 1 || int(f.want) > 3) return "want";
  if (const char* what = badCard(f.card)) return what;
  return badLive(f.live, 6);
}

// --- the run

struct Sample {
  uint8_t bytes[pet::kFrameMax];
  size_t len;
  uint8_t mac[6];
};

Sample goodSample(pet::Pcg32& rng) {
  Sample s = {};
  if (rng.below(4) == 0) {
    s.len = pet::encode(randomSeat(rng), s.bytes, sizeof(s.bytes));
  } else {
    const pet::TableFrame t = randomTable(rng);
    s.len = pet::encode(t, s.bytes, sizeof(s.bytes));
    std::memcpy(s.mac, t.seats[t.hostSeat].mac, 6);
  }
  return s;
}

struct Part {
  uint8_t at, len;
};
constexpr Part kSeatParts[] = {{0, 36}, {1, 6}, {7, 4}};  // the whole record, its MAC, its nonce

// What a few wrong bytes never make: a number of four zeros, a seat part that is there twice, or two that changed
// places.
void damageBlock(Sample& s, pet::Pcg32& rng) {
  const bool isTable = s.bytes[4] == 1;
  if (!isTable || rng.below(3) == 0) {
    std::memset(s.bytes + rng.below(uint32_t(s.len) - 3), 0, 4);
    return;
  }
  const Part part = kSeatParts[rng.below(3)];
  const uint32_t seats = s.bytes[18], first = rng.below(seats), second = (first + 1 + rng.below(seats - 1)) % seats;
  uint8_t* const a = s.bytes + 32 + 36 * first + part.at;
  uint8_t* const b = s.bytes + 32 + 36 * second + part.at;
  if (rng.below(2)) std::copy(a, a + part.len, b);
  else std::swap_ranges(a, a + part.len, b);
}

// 1 of 8 frames is noise behind a good header, 2 have a damaged block, the others one to three wrong bytes. Some get
// a wrong length: the bytes behind it stay, as in a slot of the ring, and must not make the frame a good one.
void damage(Sample& s, pet::Pcg32& rng) {
  const uint32_t how = rng.below(8);
  if (how == 0) {
    for (size_t i = 16; i < sizeof(s.bytes); ++i) s.bytes[i] = uint8_t(rng.next());
  } else if (how <= 2) {
    damageBlock(s, rng);
  } else {
    const uint32_t wrong = 1 + rng.below(3);
    for (uint32_t i = 0; i < wrong; ++i) {
      uint8_t& byte = s.bytes[rng.below(uint32_t(s.len))];
      byte = rng.below(2) ? uint8_t(rng.next()) : uint8_t(byte ^ (1u << rng.below(8)));
    }
  }
  if (rng.below(8) == 0) s.len = rng.below(uint32_t(sizeof(s.bytes)) + 1);
}

void test_whatever_is_accepted_is_in_range() {
  pet::Pcg32 rng(20261223u, 7u);
  Sample good = {};
  pet::TableFrame table;
  pet::SeatFrame seat;
  uint32_t kinds[4] = {};
  for (uint32_t i = 0; i < kFrames; ++i) {
    if (i % 16 == 0) {
      good = goodSample(rng);
      const pet::FrameKind kind = pet::decode(good.bytes, good.len, good.mac, table, seat);
      TEST_ASSERT_TRUE_MESSAGE(kind == pet::FrameKind::Table || kind == pet::FrameKind::Seat, "good frame dropped");
    }
    Sample s = good;
    damage(s, rng);
    const pet::FrameKind kind = pet::decode(s.bytes, s.len, s.mac, table, seat);
    ++kinds[int(kind)];
    const char* what = nullptr;
    if (kind == pet::FrameKind::Table) what = badTable(table, s.len, s.mac);
    if (kind == pet::FrameKind::Seat) what = badSeatFrame(seat, s.len);
    if (kind == pet::FrameKind::OtherVersionTable && s.len < 16) what = "no whole header";
    if (what) {
      char line[64];
      std::snprintf(line, sizeof(line), "frame %u: %s", unsigned(i), what);
      TEST_FAIL_MESSAGE(line);
    }
  }
  // The run means something only when it reached all four answers often.
  TEST_ASSERT_GREATER_THAN_UINT32(kFrames / 10, kinds[int(pet::FrameKind::Bad)]);
  TEST_ASSERT_GREATER_THAN_UINT32(kFrames / 10, kinds[int(pet::FrameKind::Table)]);
  TEST_ASSERT_GREATER_THAN_UINT32(kFrames / 20, kinds[int(pet::FrameKind::Seat)]);
  TEST_ASSERT_GREATER_THAN_UINT32(0u, kinds[int(pet::FrameKind::OtherVersionTable)]);
}

}  // namespace

void run_wire_random_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_whatever_is_accepted_is_in_range);
}
